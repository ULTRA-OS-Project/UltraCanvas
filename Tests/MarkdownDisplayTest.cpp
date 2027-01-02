// Tests/MarkdownDisplayTest.cpp
// UltraCanvasMarkdownDisplay drawn into a surface with no window: the view
// draws in its own coordinates, so it looks the same wherever it stands in its
// parent, and its blocks lie one under the other.
//
// It drew at its place in the parent on top of the context's own offset -
// blank as soon as that place was not the parent's top left corner - and gave
// every block the rectangle of the whole view, so that at 0,0 a heading, the
// paragraphs and a list lay on top of each other.
//
// Then its colours: the theme's, changing with it, every text readable on
// what it stands on in each look; a style set by hand stays. It was a white
// page with dark text in every theme.
// Author: UltraCanvas Framework

#include "Plugins/Text/UltraCanvasMarkdown.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"

#include <cairo/cairo.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << "\n";
    if (!condition) ++g_failures;
}

// A white surface an element is drawn into.
struct Canvas {
    std::unique_ptr<IRenderContext> ctx;
    cairo_surface_t* surface = nullptr;
    int width = 0, height = 0;

    Canvas(int w, int h) : width(w), height(h) {
        ctx = CreateRenderContext(Size2Di(w, h), nullptr);
        cairo_t* cr = ctx ? static_cast<cairo_t*>(ctx->GetNativeContext()) : nullptr;
        if (!cr) return;
        surface = cairo_get_target(cr);
        cairo_save(cr);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_paint(cr);
        cairo_restore(cr);
    }

    uint32_t At(int x, int y) const {
        const unsigned char* data = cairo_image_surface_get_data(surface);
        return reinterpret_cast<const uint32_t*>(data + y * cairo_image_surface_get_stride(surface))[x] & 0x00FFFFFFu;
    }
    void Flush() const { cairo_surface_flush(surface); }
};

struct Page {
    std::shared_ptr<UltraCanvasContainer> parent;
    std::shared_ptr<UltraCanvasMarkdownDisplay> view;
};

Page MakePage(float x, float y, float w, float h, const std::string& markdown) {
    Page page;
    page.parent = std::make_shared<UltraCanvasContainer>("Parent", 0, 0, 500, 400);
    page.view = CreateMarkdownDisplay("View", x, y, w, h);
    page.view->SetMarkdownText(markdown);
    page.parent->AddChild(page.view);
    return page;
}

void Draw(Page& page, Canvas& canvas) {
    page.parent->Render(canvas.ctx.get(), Rect2Df(0, 0, canvas.width, canvas.height));
    canvas.Flush();
}

// The bands of rows with something drawn in them, in a part of the surface.
struct Band { int from, to; };
std::vector<Band> InkBands(const Canvas& canvas, int x, int y, int w, int h) {
    std::vector<Band> bands;
    bool in = false;
    for (int row = y; row < y + h; ++row) {
        bool ink = false;
        for (int col = x; col < x + w && !ink; ++col) ink = canvas.At(col, row) != 0x00FFFFFFu;
        if (ink && !in) bands.push_back({row, row});
        if (ink) bands.back().to = row;
        in = ink;
    }
    return bands;
}

const std::string kDocument =
    "# A heading\n"
    "The first paragraph of the page.\n"
    "\n"
    "The second one, with **bold** words.\n"
    "\n"
    "- a point\n"
    "- another point\n"
    "\n"
    "> A quote\n"
    "\n"
    "```\nint a = 1;\nint b = 2;\n```\n"
    "---\n"
    "The last paragraph.\n";

void TestSameEverywhere() {
    std::cout << "\nThe view away from its parent's corner\n";
    const int w = 320, h = 330, x = 90, y = 40;
    Canvas corner(500, 400), away(500, 400);
    Page atCorner = MakePage(0, 0, w, h, kDocument);
    Page atPlace = MakePage(x, y, w, h, kDocument);
    Draw(atCorner, corner);
    Draw(atPlace, away);

    int inkCorner = 0, inkAway = 0, different = 0, outside = 0;
    for (int row = 0; row < h; ++row) {
        for (int col = 0; col < w; ++col) {
            const uint32_t a = corner.At(col, row), b = away.At(col + x, row + y);
            if (a != 0x00FFFFFFu) ++inkCorner;
            if (b != 0x00FFFFFFu) ++inkAway;
            if (a != b) ++different;
        }
    }
    for (int row = 0; row < 400; ++row) {
        for (int col = 0; col < 500; ++col) {
            const bool inside = col >= x && col < x + w && row >= y && row < y + h;
            if (!inside && away.At(col, row) != 0x00FFFFFFu) ++outside;
        }
    }
    Check(inkCorner > 500, "at 0,0 something is drawn (" + std::to_string(inkCorner) + " pixels)");
    Check(inkAway > 500, "at 90,40 too (" + std::to_string(inkAway) + " pixels)");
    Check(different == 0, "the same picture, moved (" + std::to_string(different) + " pixels differ)");
    Check(outside == 0, "nothing outside the view");
}

void TestBlocksUnderEachOther() {
    std::cout << "\nBlocks one under the other\n";
    Canvas canvas(500, 400);
    Page page = MakePage(30, 20, 400, 300, "First\n\nSecond\n\nThird\n\nFourth\n");
    Draw(page, canvas);
    const std::vector<Band> lines = InkBands(canvas, 30, 20, 380, 300);
    Check(lines.size() == 4, "four paragraphs are four lines of text (" + std::to_string(lines.size()) + ")");

    // Two texts in one place would show the ink of both: a long first
    // paragraph wraps, and the second starts below all of it.
    std::string words;
    for (int i = 0; i < 60; ++i) words += "word ";
    Canvas alone(500, 400), both(500, 400);
    Page longOnly = MakePage(0, 0, 200, 380, words);
    Page longAndNext = MakePage(0, 0, 200, 380, words + "\n\nNext");
    Draw(longOnly, alone);
    Draw(longAndNext, both);
    const std::vector<Band> first = InkBands(alone, 0, 0, 180, 380);
    const std::vector<Band> two = InkBands(both, 0, 0, 180, 380);
    Check(first.size() > 3, "a long paragraph wraps (" + std::to_string(first.size()) + " lines)");
    Check(two.size() == first.size() + 1 && two.back().from > first.back().to,
          "the next one stands below its last line");
}

void TestWidthChange() {
    std::cout << "\nAnother width\n";
    std::string words;
    for (int i = 0; i < 60; ++i) words += "word ";
    Canvas canvas(500, 400);
    Page page = MakePage(0, 0, 450, 380, words + "\n\nNext");
    Draw(page, canvas);
    const int wide = page.view->GetContentHeight();
    page.view->SetSize(180, 380);
    Canvas narrowed(500, 400);
    Draw(page, narrowed);
    Check(page.view->GetContentHeight() > wide, "a narrower view wraps again and is higher (" + std::to_string(wide) +
                                                    " to " + std::to_string(page.view->GetContentHeight()) + ")");
}

void TestScrolling() {
    std::cout << "\nScrolling, away from the corner\n";
    const int w = 300, h = 200, x = 100, y = 60;
    std::string text;
    for (int i = 1; i <= 40; ++i) text += "Paragraph " + std::to_string(i) + "\n\n";
    Page page = MakePage(x, y, w, h, text);
    Canvas canvas(500, 400);
    Draw(page, canvas);
    const MarkdownStyle style = page.view->GetStyle();
    const int room = style.scrollbarStyle.Gutter();
    const int barX = x + w - room / 2 - 1;
    // The bar's colours are translucent over the page
    auto over = [](const Color& c, Color ground) {
        ground = ground.Blend(Color(c.r, c.g, c.b), static_cast<float>(c.a) / 255.0f);
        return ground;
    };
    const Color track = over(style.scrollbarStyle.trackColor, style.backgroundColor);
    const Color thumb = over(style.scrollbarStyle.thumbColor, track);
    auto closeTo = [](uint32_t pixel, const Color& c) {
        return std::abs(static_cast<int>(pixel >> 16 & 255) - c.r) <= 3 && std::abs(static_cast<int>(pixel >> 8 & 255) - c.g) <= 3 &&
               std::abs(static_cast<int>(pixel & 255) - c.b) <= 3;
    };
    Check(page.view->MaxScrollOffset() > 0, "the text is longer than the view");
    Check(closeTo(canvas.At(barX, y + 12), thumb), "the thumb is at the top of the view's right edge");
    Check(closeTo(canvas.At(barX, y + h - 12), track), "the track reaches its bottom");

    page.view->ScrollTo(page.view->MaxScrollOffset());
    Canvas end(500, 400);
    Draw(page, end);
    Check(closeTo(end.At(barX, y + h - 12), thumb), "at the end the thumb is at the bottom");
    const std::vector<Band> lines = InkBands(end, x, y, w - room, h);
    Check(!lines.empty() && lines.back().to < y + h - 5, "and the last paragraph is whole");

    // The pointer's place is the view's own: a press at the top of the track,
    // while the thumb is at the bottom, turns a page back.
    int reported = -1;
    page.view->SetScrollChangedCallback([&](float offset) { reported = static_cast<int>(offset); });
    const int before = page.view->GetScrollOffset();
    UCEvent press;
    press.type = UCEventType::MouseDown;
    press.button = UCMouseButton::Left;
    press.pointer.x = w - room / 2;
    press.pointer.y = 6;
    UltraCanvasUIElement& element = *page.view;
    Check(element.OnEvent(press), "a press on the track is taken");
    Check(reported >= 0 && page.view->GetScrollOffset() < before, "and scrolls back (" + std::to_string(before) +
                                                                      " to " + std::to_string(page.view->GetScrollOffset()) + ")");

    // A shorter text: not left scrolled past its end
    page.view->SetMarkdownText("Short");
    Canvas shorter(500, 400);
    Draw(page, shorter);
    Check(page.view->GetScrollOffset() == 0 && InkBands(shorter, x, y, w, h).size() == 1, "a short text after it shows from its start");
    press.pointer.y = h / 2;
    Check(!element.OnEvent(press), "and has no bar left to press");
}

// ===== THE THEME =====

struct Named { const char* name; UltraCanvasTheme theme; };
std::vector<Named> Themes() {
    return {{"light", UltraCanvasTheme::Light()}, {"dark", UltraCanvasTheme::Dark()},
            {"light, high contrast", UltraCanvasTheme::LightHighContrast()},
            {"dark, high contrast", UltraCanvasTheme::DarkHighContrast()}};
}

void TestStyleFromTheme() {
    std::cout << "\nThe style from the theme\n";
    for (const Named& n : Themes()) {
        const MarkdownStyle s = MarkdownStyle::FromTheme(n.theme);
        auto over = [&](const Color& ink, const Color& ground, double least, const std::string& what) {
            const double c = UltraCanvasTheme::Contrast(ink, ground);
            Check(c >= least, std::string(n.name) + ": " + what + " " + std::to_string(c).substr(0, 4) + " : 1");
        };
        const double coloured = n.theme.highContrast ? 7.0 : 4.5;
        over(s.textColor, s.backgroundColor, 7.0, "text on the page");
        over(s.textColor, s.quoteBackgroundColor, 7.0, "text in a quote");
        double heading = 21.0;
        for (const Color& c : s.headerColors) heading = std::min(heading, UltraCanvasTheme::Contrast(c, s.backgroundColor));
        Check(heading >= 7.0, std::string(n.name) + ": every heading " + std::to_string(heading).substr(0, 4) + " : 1");
        over(s.codeTextColor, s.codeBlockBackgroundColor, coloured, "code in its block");
        over(s.linkColor, s.backgroundColor, coloured, "a link");
        over(s.linkHoverColor, s.backgroundColor, coloured, "a link under the pointer");
        over(s.linkVisitedColor, s.backgroundColor, coloured, "a visited link");
        over(s.bulletColor, s.backgroundColor, 4.5, "a bullet");
        over(s.quoteBarColor, s.quoteBackgroundColor, 3.0, "a quote's bar");
        over(s.horizontalRuleColor, s.backgroundColor, 3.0, "a rule");
    }
    Check(MarkdownStyle::FromTheme(UltraCanvasTheme::Light()).backgroundColor == Colors::White, "the light page is white paper");
    MarkdownStyle base = MarkdownStyle::DocumentStyle();
    const MarkdownStyle themed = MarkdownStyle::FromTheme(UltraCanvasTheme::Dark(), base);
    Check(themed.fontFamily == base.fontFamily && themed.fontSize == base.fontSize && themed.lineHeight == base.lineHeight,
          "a base's own font and distances stay");
    UltraCanvasTheme own = UltraCanvasTheme::Dark();
    own.SetRole("markdown.page", Color(10, 20, 30));
    Check(MarkdownStyle::FromTheme(own).backgroundColor == Color(10, 20, 30), "a theme can name the page itself");
}

void TestFollowing() {
    std::cout << "\nA view that follows it\n";
    const bool followed = UltraCanvasUIElement::FollowThemeByDefault();
    UltraCanvasUIElement::SetFollowThemeByDefault(true);
    const std::string text = "# Heading\n\nA paragraph\n\n```\ncode\n```\n\n> a quote\n\n- an item\n\n---\n";
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    Page page = MakePage(40, 30, 400, 340, text);
    auto at = [](const Color& c) { return static_cast<uint32_t>(c.r) << 16 | static_cast<uint32_t>(c.g) << 8 | c.b; };
    for (const char* round : {"first", "again"}) {
        for (const Named& n : Themes()) {
            UltraCanvasTheme::SetCurrent(n.theme);
            page.parent->OnThemeChanged(n.theme);
            Canvas canvas(500, 400);
            Draw(page, canvas);
            const MarkdownStyle wanted = MarkdownStyle::FromTheme(n.theme);
            bool ink = false, block = false;
            for (int y = 31; y < 369; ++y)
                for (int x = 41; x < 420; ++x) {
                    ink = ink || canvas.At(x, y) == at(wanted.textColor);
                    block = block || canvas.At(x, y) == at(wanted.codeBlockBorderColor);
                }
            Check(canvas.At(42, 360) == at(wanted.backgroundColor) && ink && block,
                  std::string(n.name) + ", " + round + ": page, text and code block drawn in its colours");
        }
    }
    // One with a style of its own, and one in an application that does not follow
    page.view->SetStyle(MarkdownStyle::Default());
    page.parent->OnThemeChanged(UltraCanvasTheme::Dark());
    Canvas kept(500, 400);
    Draw(page, kept);
    Check(!page.view->GetFollowTheme() && kept.At(42, 360) == 0xFFFFFFu, "a style set by hand stays");
    UltraCanvasUIElement::SetFollowThemeByDefault(false);
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
    UltraCanvasMarkdownDisplay alone("alone", 0, 0, 100, 100);
    Check(alone.GetStyle().backgroundColor == Colors::White, "and so does an application that has its own look");
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    UltraCanvasUIElement::SetFollowThemeByDefault(followed);
}

} // namespace

int main() {
    std::cout << "UltraCanvasMarkdownDisplay\n";
    Canvas probe(10, 10);
    if (!probe.surface || cairo_image_surface_get_data(probe.surface) == nullptr) {
        std::cout << "  [FAIL] no offscreen surface\n";
        return 1;
    }
    TestSameEverywhere();
    TestBlocksUnderEachOther();
    TestWidthChange();
    TestScrolling();
    TestStyleFromTheme();
    TestFollowing();
    std::cout << (g_failures ? "\nFAILED: " : "\nAll passed: ") << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}

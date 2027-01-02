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
//
// Then the formats inside a line: bold, italic, strikethrough, code and links
// are drawn as such in every kind of block - held against the same words laid
// out by hand - and a link can be pointed at and clicked. Their markup was
// drawn as text, "<tt>Q5</tt>", measured at another length than it was drawn
// at, and the paragraph cut off with an ellipsis.
// Author: UltraCanvas Framework

#include "Plugins/Text/UltraCanvasMarkdown.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasTheme.h"

#include <cairo/cairo.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <functional>
#include <limits>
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
        over(s.codeTextColor, s.codeBackgroundColor, coloured, "code in a line");
        over(s.linkColor, s.backgroundColor, coloured, "a link");
        over(s.linkColor, s.quoteBackgroundColor, coloured, "a link in a quote");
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

// ===== FORMATS INSIDE A LINE =====

void TestInlineMarkup() {
    std::cout << "\nFormats inside a line, as markup\n";
    struct Case { const char* written; const char* markup; const char* shown; };
    const Case cases[] = {
        {"a **bold** word", "a <b>bold</b> word", "a bold word"},
        {"*one* and _two_", "<i>one</i> and <i>two</i>", "one and two"},
        {"***both***", "<b><i>both</i></b>", "both"},
        {"**bold with *italic* in it**", "<b>bold with <i>italic</i> in it</b>", "bold with italic in it"},
        {"~~gone~~", "<s>gone</s>", "gone"},
        {"H~2~O, m^2^", "H<sub>2</sub>O, m<sup>2</sup>", "H2O, m2"},
        {"in `Q5` now", "in <tt>Q5</tt> now", "in Q5 now"},
        {"`*p = a_b_c`", "<tt>*p = a_b_c</tt>", "*p = a_b_c"},
        {"`a < b && c`", "<tt>a &lt; b &amp;&amp; c</tt>", "a < b && c"},
        {"``a`b``", "<tt>a`b</tt>", "a`b"},
        {"a [link](https://x.org) here", "a <u>link</u> here", "a link here"},
        {"[**bold** one](u)", "<u><b>bold</b> one</u>", "bold one"},
        {"**[a](b)**", "<b><u>a</u></b>", "a"},
        // What is no markup stays as it is written
        {"a < b && c > d", "a &lt; b &amp;&amp; c &gt; d", "a < b && c > d"},
        {"<b>no tag</b> &amp;", "&lt;b&gt;no tag&lt;/b&gt; &amp;amp;", "<b>no tag</b> &amp;"},
        {"2 * 3 * 4", "2 * 3 * 4", "2 * 3 * 4"},
        {"snake_case_name", "snake_case_name", "snake_case_name"},
        {"\\*no emphasis\\*", "*no emphasis*", "*no emphasis*"},
        {"C:\\dir", "C:\\dir", "C:\\dir"},
        {"a ` and ** alone", "a ` and ** alone", "a ` and ** alone"},
        {"[ ] open, [x] done, [a]()", "[ ] open, [x] done, [a]()", "[ ] open, [x] done, [a]()"},
        {"a picture ![of it](a.png)", "a picture ![of it](a.png)", "a picture ![of it](a.png)"},
    };
    Canvas canvas(10, 10);
    for (const Case& c : cases) {
        const std::string markup = MarkdownInlineConverter::ConvertToPangoMarkup(c.written);
        const std::string shown = canvas.ctx->CreateTextLayout(markup, true)->GetText();
        Check(markup == c.markup && shown == c.shown, std::string(c.written) + "  ->  " + markup);
    }

    // In a style's colours, with where the links are in the text that is shown
    const MarkdownStyle style = MarkdownStyle::DarkMode();
    std::vector<MarkdownLink> links;
    const std::string line = "`x` <&> **[first **one**](https://x.org/a_(b) \"title\")**, [2nd](<u v>) \xC3\xA4 [3rd](c)";
    const std::string markup = MarkdownInlineConverter::ConvertToPangoMarkup(line, style, 20.0f, links);
    const std::string shown = canvas.ctx->CreateTextLayout(markup, true)->GetText();
    Check(shown == "x <&> first one, 2nd \xC3\xA4 3rd", "in colours: " + shown);
    std::string found;
    for (const MarkdownLink& link : links) {
        found += shown.substr(link.start, link.end - link.start) + "=" + link.url + ";";
    }
    Check(found == "first one=https://x.org/a_(b);2nd=u v;3rd=c;", "its links: " + found);

    // Nothing a file may hold leaves the text empty or the markup shown
    std::string deep = "x";
    for (int i = 0; i < 3000; ++i) deep = (i % 2 ? "*a " : "_b ") + deep + (i % 2 ? " c*" : " d_");
    const std::string deepShown = canvas.ctx->CreateTextLayout(MarkdownInlineConverter::ConvertToPangoMarkup(deep), true)->GetText();
    Check(deepShown.find("<i>") == std::string::npos && deepShown.find(" x ") != std::string::npos, "three thousand formats inside one another");
    const std::string broken = MarkdownInlineConverter::ConvertToPangoMarkup("**\xFF\xC3** and text");
    Check(canvas.ctx->CreateTextLayout(broken, true)->GetText().find("<b>") == std::string::npos, "bytes that are no UTF-8");
}

using Attributes = std::vector<std::unique_ptr<ITextAttribute>>;

// The words of a line laid out by hand, without markup: each piece with its
// own attributes.
struct Piece {
    std::string text;
    std::function<void(Attributes&)> format;
};

// The box the text takes.
struct Drawn { int lines, width, height; };
Drawn DrawByHand(Canvas& canvas, const std::vector<Piece>& pieces, const FontStyle& font,
                 const Color& ink, const Color& ground, int x, int y, int width) {
    std::string all;
    for (const Piece& piece : pieces) all += piece.text;
    auto layout = canvas.ctx->CreateTextLayout(all, false);
    layout->SetFontStyle(font);
    layout->SetWrap(TextWrap::WrapWordChar);
    layout->SetExplicitWidth(width);
    int from = 0;
    for (const Piece& piece : pieces) {
        Attributes attributes;
        if (piece.format) piece.format(attributes);
        const int to = from + static_cast<int>(piece.text.size());
        for (auto& attribute : attributes) {
            attribute->SetRange(from, to);
            layout->InsertAttribute(std::move(attribute));
        }
        from = to;
    }
    auto plain = TextAttributeFactory::CreateHypenation(false);
    plain->SetRange(0, std::numeric_limits<int>::max());
    layout->InsertAttribute(std::move(plain));
    canvas.ctx->SetFillPaint(ground);
    canvas.ctx->FillRectangle(Rect2Dd(0, 0, canvas.width, canvas.height));
    canvas.ctx->SetTextPaint(ink);
    canvas.ctx->DrawTextLayout(*layout, Point2Dd(x, y));
    canvas.Flush();
    return {layout->GetLineCount(), width, static_cast<int>(std::ceil(layout->GetLayoutHeight()))};
}

int Differences(const Canvas& a, const Canvas& b, int x, int y, int w, int h) {
    int count = 0;
    for (int row = y; row < y + h; ++row)
        for (int col = x; col < x + w; ++col)
            if (a.At(col, row) != b.At(col, row)) ++count;
    return count;
}

void TestFormattedBlocks() {
    std::cout << "\nFormats in every kind of block\n";
    const MarkdownStyle style = MarkdownStyle::Default();
    const std::string line = "A **bold** and *italic* word, ~~gone~~, `a<b` and [a link](https://x.org) & more";
    auto pieces = [&](float size) {
        return std::vector<Piece>{
            {"A ", {}},
            {"bold", [](Attributes& a) { a.push_back(TextAttributeFactory::CreateFontWeight(FontWeight::Bold)); }},
            {" and ", {}},
            {"italic", [](Attributes& a) { a.push_back(TextAttributeFactory::CreateFontStyle(FontSlant::Italic)); }},
            {" word, ", {}},
            {"gone", [](Attributes& a) { a.push_back(TextAttributeFactory::CreateStrikethrough(true)); }},
            {", ", {}},
            {"a<b", [&style, size](Attributes& a) {
                a.push_back(TextAttributeFactory::CreateFontFamily(style.codeFont));
                a.push_back(TextAttributeFactory::CreateFontSize(size * style.codeFontSize / style.fontSize));
                a.push_back(TextAttributeFactory::CreateForeground(style.codeTextColor));
                a.push_back(TextAttributeFactory::CreateBackground(style.codeBackgroundColor));
            }},
            {" and ", {}},
            {"a link", [&style](Attributes& a) {
                a.push_back(TextAttributeFactory::CreateForeground(style.linkColor));
                a.push_back(TextAttributeFactory::CreateUnderline(UCUnderlineType::UnderlineSingle));
            }},
            {" & more", {}},
        };
    };
    struct Block { const char* name; const char* marker; float size; bool bold; Color ink, ground; int x, y; };
    const Block blocks[] = {
        {"a paragraph", "", style.fontSize, false, style.textColor, style.backgroundColor, 10, 10},
        {"a heading", "# ", style.headerSizes[0], true, style.headerColors[0], style.backgroundColor, 10, 10},
        {"a small heading", "#### ", style.headerSizes[3], true, style.headerColors[3], style.backgroundColor, 10, 10},
        {"a list item", "- ", style.fontSize, false, style.textColor, style.backgroundColor, 10 + style.listIndent, 10},
        {"a numbered one", "7. ", style.fontSize, false, style.textColor, style.backgroundColor, 10 + style.listIndent, 10},
        {"a quote", "> ", style.fontSize, false, style.textColor, style.quoteBackgroundColor, 10 + style.quoteIndent, 20},
    };
    for (const Block& block : blocks) {
        // Wide enough for one line, and so narrow that it wraps
        for (const int w : {480, 190}) {
            FontStyle font;
            font.fontFamily = style.fontFamily;
            font.fontSize = block.size;
            if (block.bold) font.fontWeight = FontWeight::Bold;
            const int right = w - 10 - style.scrollbarStyle.Gutter();
            const int width = right - block.x;
            Canvas wanted(500, 400), drawn(500, 400);
            const Drawn text = DrawByHand(wanted, pieces(block.size), font, block.ink, block.ground, block.x, block.y, width);
            Page page = MakePage(0, 0, w, 380, block.marker + line + "\n\n---\n");
            page.view->SetStyle(style);
            Draw(page, drawn);
            const int ink = Differences(wanted, Canvas(500, 400), block.x, block.y, text.width, text.height);
            const int different = Differences(wanted, drawn, block.x, block.y, text.width, text.height);
            Check(ink > 300 && different == 0 && (text.lines > 1 || w > 400),
                  std::string(block.name) + " in " + std::to_string(text.lines) + " line(s): " + std::to_string(different) + " pixels differ");
            const std::vector<Band> atEdge = InkBands(drawn, right - 2, 0, 1, 380);
            Check(!atEdge.empty() && atEdge.back().from > block.y + text.height, "  and what follows stands below it");
        }
    }

    // A table's line has its formats too
    Canvas table(500, 400);
    Page page = MakePage(0, 0, 400, 300, "| **a** | `b` | [c](d) |");
    page.view->SetStyle(style);
    Draw(page, table);
    auto has = [&](const Canvas& canvas, const Color& c) {
        const uint32_t wanted = static_cast<uint32_t>(c.r) << 16 | static_cast<uint32_t>(c.g) << 8 | c.b;
        for (int y = 0; y < 300; ++y)
            for (int x = 0; x < 380; ++x)
                if (canvas.At(x, y) == wanted) return true;
        return false;
    };
    Check(has(table, style.codeBackgroundColor) && has(table, style.linkColor), "a table's line: code and link in their colours");

    // A code block is as it is written
    const std::string code = "if (**p < `q` && r) [x](y)";
    Canvas plain(500, 400), block(500, 400);
    plain.ctx->SetFillPaint(style.codeBlockBackgroundColor);
    plain.ctx->FillRectangle(Rect2Dd(0, 0, 500, 400));
    plain.ctx->SetFontFace(style.codeFont, FontWeight::Normal, FontSlant::Normal);
    plain.ctx->SetFontSize(style.codeFontSize);
    plain.ctx->SetTextPaint(style.codeTextColor);
    plain.ctx->DrawText(code, Point2Dd(10 + style.codeBlockPadding, 10 + style.codeBlockPadding));
    plain.Flush();
    Page codePage = MakePage(0, 0, 400, 300, "```\n" + code + "\n```\n");
    codePage.view->SetStyle(style);
    Draw(codePage, block);
    Check(Differences(plain, block, 12, 12, 300, 18) == 0 && InkBands(block, 20, 12, 200, 18).size() > 0, "a code block stays as it is written");
}

void TestLinks() {
    std::cout << "\nLinks under the pointer\n";
    const int x = 60, y = 40, w = 300, h = 200;
    Page page = MakePage(x, y, w, h, "[first](https://x.org/1) word [second](https://x.org/2)\n");
    MarkdownStyle style = MarkdownStyle::Default();
    style.linkUnderline = false;
    page.view->SetStyle(style);
    std::string clicked;
    page.view->SetLinkClickCallback([&](const std::string& url) { clicked += url + ";"; });
    UltraCanvasUIElement& element = *page.view;
    auto send = [&](UCEventType type, int px, int py) {
        UCEvent event;
        event.type = type;
        event.button = UCMouseButton::Left;
        event.pointer.x = px;
        event.pointer.y = py;
        return element.OnEvent(event);
    };
    // The columns of the view with a colour in them, as first and last
    auto columns = [&](const Color& c, int& first, int& last) {
        Canvas canvas(500, 400);
        Draw(page, canvas);
        const uint32_t wanted = static_cast<uint32_t>(c.r) << 16 | static_cast<uint32_t>(c.g) << 8 | c.b;
        first = last = -1;
        for (int col = 0; col < w; ++col)
            for (int row = 0; row < h; ++row)
                if (canvas.At(x + col, y + row) == wanted) {
                    if (first < 0) first = col;
                    last = col;
                }
        return first >= 0;
    };
    int first = 0, last = 0;
    Check(columns(style.linkColor, first, last), "two links are drawn in the link colour");
    const int line = 17, one = first + 6, two = last - 6, between = (first + last) / 2 - 6;

    Check(send(UCEventType::MouseMove, one, line) && element.GetMouseCursor() == UCMouseCursor::Hand, "over a link the pointer is a hand");
    int from = 0, to = 0;
    Check(columns(style.linkHoverColor, from, to) && from <= one && to >= one && to < between, "and it alone has the hover colour");
    Check(send(UCEventType::MouseMove, between, line) && element.GetMouseCursor() == UCMouseCursor::Default &&
              !columns(style.linkHoverColor, from, to), "beside it neither");
    send(UCEventType::MouseMove, two, line);
    send(UCEventType::MouseLeave, -1, -1);
    Check(element.GetMouseCursor() == UCMouseCursor::Default && !columns(style.linkHoverColor, from, to), "nor when the pointer leaves");

    Check(send(UCEventType::MouseDown, two, line) && send(UCEventType::MouseUp, two, line) && clicked == "https://x.org/2;",
          "a click says which address: " + clicked);
    Check(columns(style.linkVisitedColor, from, to) && from > between, "the link is a visited one then");
    clicked.clear();
    Check(!send(UCEventType::MouseDown, between, line) && !send(UCEventType::MouseUp, between, line), "a click beside a link is not taken");
    send(UCEventType::MouseDown, one, line);
    send(UCEventType::MouseUp, between, line);
    Check(clicked.empty(), "one let go beside the link follows nothing");

    // A callback that shows another text, as one that follows links does
    page.view->SetLinkClickCallback([&](const std::string&) { page.view->SetMarkdownText("The next page"); });
    send(UCEventType::MouseMove, one, line);
    send(UCEventType::MouseDown, one, line);
    send(UCEventType::MouseUp, one, line);
    Check(page.view->GetMarkdownText() == "The next page" && element.GetMouseCursor() == UCMouseCursor::Default &&
              !columns(style.linkColor, from, to), "the callback can show another text");

    // Scrolled: the link is where it is seen
    std::string text;
    for (int i = 0; i < 40; ++i) text += "A paragraph\n\n";
    page.view->SetMarkdownText(text + "[last](https://x.org/3)");
    page.view->SetLinkClickCallback([&](const std::string& url) { clicked += url + ";"; });
    Canvas canvas(500, 400);
    Draw(page, canvas);
    page.view->ScrollTo(page.view->MaxScrollOffset());
    Draw(page, canvas);
    for (int row = h - 30; row < h && clicked.empty(); row += 4) {
        send(UCEventType::MouseDown, 16, row);
        send(UCEventType::MouseUp, 16, row);
    }
    Check(clicked == "https://x.org/3;", "one at the end of a long text, scrolled to");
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
    TestInlineMarkup();
    TestFormattedBlocks();
    TestLinks();
    std::cout << (g_failures ? "\nFAILED: " : "\nAll passed: ") << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}

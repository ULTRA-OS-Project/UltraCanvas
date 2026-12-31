// Tests/SpreadsheetThemeTest.cpp
// UltraCanvasSpreadsheet and the theme, drawn into a surface with no window:
// the sheet, its headers, bars and tabs take the theme's colours and change
// with it; a cell's own colours are fitted to a dark sheet and stay readable;
// a printed cell keeps the document's colours on white paper.
//
// The grid drew itself in fixed colours, so it stood white in a dark window.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework

#include "UltraCanvasRenderContext.h"
#include "UltraCanvasSpreadsheet.h"
#include "UltraCanvasTheme.h"

#include <cairo/cairo.h>

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <map>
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

struct Canvas {
    std::unique_ptr<IRenderContext> ctx;
    cairo_surface_t* surface = nullptr;
    int width = 0, height = 0;

    Canvas(int w, int h, const Color& ground) : width(w), height(h) {
        ctx = CreateRenderContext(Size2Di(w, h), nullptr);
        cairo_t* cr = ctx ? static_cast<cairo_t*>(ctx->GetNativeContext()) : nullptr;
        if (!cr) return;
        surface = cairo_get_target(cr);
        cairo_save(cr);
        cairo_set_source_rgb(cr, ground.r / 255.0, ground.g / 255.0, ground.b / 255.0);
        cairo_paint(cr);
        cairo_restore(cr);
    }
    Color At(int x, int y) const {
        const unsigned char* data = cairo_image_surface_get_data(surface);
        const uint32_t p = reinterpret_cast<const uint32_t*>(data + y * cairo_image_surface_get_stride(surface))[x];
        return Color((p >> 16) & 255, (p >> 8) & 255, p & 255);
    }
    // The colour most of a rectangle has.
    Color Ground(const Rect2Di& r) const {
        std::map<uint32_t, int> count;
        for (int y = r.y; y < r.y + r.height; ++y)
            for (int x = r.x; x < r.x + r.width; ++x) {
                const Color c = At(x, y);
                ++count[static_cast<uint32_t>(c.r) << 16 | static_cast<uint32_t>(c.g) << 8 | c.b];
            }
        uint32_t best = 0;
        int most = -1;
        for (const auto& [c, n] : count) if (n > most) { most = n; best = c; }
        return Color((best >> 16) & 255, (best >> 8) & 255, best & 255);
    }
    // The strongest contrast a pixel of it has with its ground: the text's.
    double TextContrast(const Rect2Di& r) const {
        const Color ground = Ground(r);
        double strongest = 1.0;
        for (int y = r.y; y < r.y + r.height; ++y)
            for (int x = r.x; x < r.x + r.width; ++x)
                strongest = std::max(strongest, UltraCanvasTheme::Contrast(At(x, y), ground));
        return strongest;
    }
};

bool Near(const Color& a, const Color& b) {
    return std::abs(a.r - b.r) <= 2 && std::abs(a.g - b.g) <= 2 && std::abs(a.b - b.b) <= 2;
}
std::string Hex(const Color& c) {
    char text[8];
    std::snprintf(text, sizeof text, "#%02X%02X%02X", c.r, c.g, c.b);
    return text;
}

struct Named { const char* name; UltraCanvasTheme theme; };
std::vector<Named> Themes() {
    return {{"light", UltraCanvasTheme::Light()}, {"dark", UltraCanvasTheme::Dark()},
            {"light, high contrast", UltraCanvasTheme::LightHighContrast()},
            {"dark, high contrast", UltraCanvasTheme::DarkHighContrast()}};
}

constexpr int kWidth = 700, kHeight = 420;

// The colours people give cells, over no fill and over their own.
struct Sample { const char* what; std::optional<Color> fill; Color text; };
const std::vector<Sample>& Samples() {
    static const std::vector<Sample> samples = {
        {"plain text", std::nullopt, Colors::Black},
        {"dark blue text", std::nullopt, Color(0, 0, 128)},
        {"pure blue text", std::nullopt, Color(0, 0, 255)},
        {"dark red text", std::nullopt, Color(192, 0, 0)},
        {"black on yellow", Color(255, 255, 0), Colors::Black},
        {"black on light blue", Color(189, 215, 238), Colors::Black},
        {"dark red on pink", Color(255, 199, 206), Color(156, 0, 6)},
        {"white on dark blue", Color(31, 78, 121), Colors::White},
        {"black on white", Colors::White, Colors::Black},
    };
    return samples;
}

std::shared_ptr<UltraCanvasSpreadsheet> MakeSheet() {
    auto grid = std::make_shared<UltraCanvasSpreadsheet>("Grid", 0, 0, kWidth, kHeight);
    SpreadsheetSheet* sheet = grid->GetActiveSheet();
    for (size_t i = 0; i < Samples().size(); ++i) {
        const int row = static_cast<int>(i) + 1;
        SpreadsheetCell* cell = sheet->GetCell(row, 1);
        sheet->SetCellValue(row, 1, "MMMM");
        cell->SetFontColor(Samples()[i].text);
        if (Samples()[i].fill) cell->SetBackgroundColor(*Samples()[i].fill);
    }
    grid->SetActiveCell(14, 4);
    return grid;
}

Rect2Di Inside(const Rect2Di& r) { return Rect2Di(r.x + 2, r.y + 2, r.width - 4, r.height - 4); }

void TestStyle() {
    std::cout << "\nThe style from the theme\n";
    for (const Named& n : Themes()) {
        const SpreadsheetStyle s = SpreadsheetStyle::FromTheme(n.theme);
        auto over = [&](const Color& ink, const Color& ground, double least, const std::string& what) {
            const double c = UltraCanvasTheme::Contrast(ink, ground);
            Check(c >= least, std::string(n.name) + ": " + what + " " + std::to_string(c).substr(0, 4) + " : 1");
        };
        over(s.textColor, s.pageColor, 7.0, "text on the sheet");
        over(s.headerTextColor, s.headerBackgroundColor, 7.0, "a header's text");
        over(s.headerTextColor, s.sheetTabInactiveColor, 7.0, "a tab's text");
        over(s.activeHeaderTextColor, s.activeHeaderColor, 4.49, "a selected header's text");
        over(s.textColor, s.hintBackgroundColor, 7.0, "the hint's text");
        over(s.hintMutedColor, s.hintBackgroundColor, 4.5, "the hint's description");
        over(s.hintArgumentColor, s.hintBackgroundColor, 4.5, "the hint's argument");
    }
    Check(SpreadsheetStyle::FromTheme(UltraCanvasTheme::Light()).pageColor == Colors::White, "the light sheet is white paper");
    UltraCanvasTheme own = UltraCanvasTheme::Dark();
    own.SetRole("spreadsheet.page", Color(10, 20, 30));
    Check(SpreadsheetStyle::FromTheme(own).pageColor == Color(10, 20, 30), "a theme can name the sheet's page itself");
}

void TestDrawn() {
    std::cout << "\nThe grid as it is drawn, and drawn again when the theme changes\n";
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
    auto grid = MakeSheet();
    for (const Named& n : Themes()) {
        const std::string name = std::string(n.name) + ": ";
        UltraCanvasTheme::SetCurrent(n.theme);
        grid->OnThemeChanged(n.theme);   // as the application passes it on to its windows
        // A surface in a colour nothing here uses: what stays of it was not drawn.
        const Color none(255, 0, 255);
        Canvas canvas(kWidth, kHeight, none);
        grid->Render(canvas.ctx.get(), Rect2Df(0, 0, kWidth, kHeight));
        cairo_surface_flush(canvas.surface);
        const SpreadsheetStyle s = SpreadsheetStyle::FromTheme(n.theme);

        const Rect2Di empty = Inside(grid->GetCellBounds(12, 2));
        Check(Near(canvas.Ground(empty), s.pageColor), name + "an empty cell is the sheet's page " + Hex(canvas.Ground(empty)));
        const Rect2Di active = Inside(grid->GetCellBounds(14, 4));
        Check(Near(canvas.Ground(active), s.pageColor), name + "so is the active cell");
        const Rect2Di beside = grid->GetCellBounds(12, 0);   // a row that is not selected
        const Rect2Di rowHeader(beside.x - 12, beside.y + 2, 8, 12);
        Check(Near(canvas.Ground(rowHeader), s.headerBackgroundColor), name + "a row header has the headers' colour " + Hex(canvas.Ground(rowHeader)));
        Check(Near(canvas.Ground(Rect2Di(100, 6, 200, 8)), s.formulaBarBackgroundColor), name + "the formula bar");

        int white = 0, magenta = 0;
        for (int y = 0; y < kHeight; ++y)
            for (int x = 0; x < kWidth; ++x) {
                const Color c = canvas.At(x, y);
                if (c == Colors::White) ++white;
                if (c == none) ++magenta;
            }
        if (n.theme.dark) Check(white < kWidth * kHeight / 100, name + "nothing is left white (" + std::to_string(white) + " pixels)");
        Check(magenta == 0, name + "every pixel is drawn");

        for (size_t i = 0; i < Samples().size(); ++i) {
            const Sample& sample = Samples()[i];
            const Rect2Di cell = Inside(grid->GetCellBounds(static_cast<int>(i) + 1, 1));
            const Color ground = canvas.Ground(cell);
            const double contrast = canvas.TextContrast(cell);
            const double asGiven = UltraCanvasTheme::Contrast(sample.text, sample.fill.value_or(Colors::White));
            // Antialiasing keeps the thinnest strokes a little short of the text's own colour.
            Check(contrast >= std::min(4.5, asGiven) * 0.93,
                  name + sample.what + " reads " + std::to_string(contrast).substr(0, 4) + " : 1 on " + Hex(ground));
            if (!n.theme.dark) Check(ground == sample.fill.value_or(Colors::White), name + "its cell has the document's own colour");
        }
    }
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
}

void TestPrintedCell() {
    std::cout << "\nA cell on paper, under the dark theme\n";
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Dark());
    auto grid = MakeSheet();
    Canvas paper(200, 40, Colors::White);
    UltraCanvasSpreadsheet::PaintCell(paper.ctx.get(), *grid->GetActiveSheet(), 6, 1, Rect2Di(0, 0, 90, 20));   // light blue
    UltraCanvasSpreadsheet::PaintCell(paper.ctx.get(), *grid->GetActiveSheet(), 1, 1, Rect2Di(100, 0, 90, 20));  // plain
    cairo_surface_flush(paper.surface);
    Check(paper.Ground(Rect2Di(2, 2, 80, 16)) == Color(189, 215, 238), "keeps its fill");
    Check(paper.Ground(Rect2Di(102, 2, 80, 16)) == Colors::White, "a plain one is on white");
    Check(paper.TextContrast(Rect2Di(102, 2, 80, 16)) > 15.0, "in black");
    UltraCanvasTheme::SetCurrent(UltraCanvasTheme::Light());
}

void TestByHand() {
    std::cout << "\nA style set by hand\n";
    auto grid = MakeSheet();
    SpreadsheetStyle own = grid->GetStyle();
    own.pageColor = Color(250, 240, 220);
    grid->SetStyle(own);
    Check(!grid->GetFollowTheme(), "stops following the theme");
    grid->OnThemeChanged(UltraCanvasTheme::Dark());
    Check(grid->GetStyle().pageColor == Color(250, 240, 220), "and stays when it changes");
}

} // namespace

int main() {
    std::cout << "UltraCanvasSpreadsheet and the theme\n";
    Canvas probe(10, 10, Colors::White);
    if (!probe.surface || cairo_image_surface_get_data(probe.surface) == nullptr) {
        std::cout << "  [FAIL] no offscreen surface\n";
        return 1;
    }
    TestStyle();
    {
        // Nothing asked it to follow: the look it always had.
        const SpreadsheetStyle plain = std::make_shared<UltraCanvasSpreadsheet>()->GetStyle();
        Check(plain.pageColor == Colors::White && plain.headerBackgroundColor == Color(240, 240, 240),
              "without a theme policy the grid keeps its light colours");
    }
    UltraCanvasUIElement::SetFollowThemeByDefault(true);   // as the application's theme policy does
    TestDrawn();
    TestPrintedCell();
    TestByHand();
    std::cout << (g_failures ? "\nFAILED: " : "\nAll passed: ") << g_failures << " failure(s)\n";
    return g_failures ? 1 : 0;
}

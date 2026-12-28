// Tests/TextAreaResizeWrapTest.cpp
// A text area that changes its width breaks its lines anew. It kept the line
// breaks of the old width when a container gave it its new size through
// SetBounds: in a window made smaller the ends of the lines were cut off, and
// in one made larger the text stayed narrow. A table on the page hid it from
// the check that was there, because tables were sized to the new width.
//
// The measure is a second area of the same size that never had another one:
// after each resize the two must look the same. Plain text and Markdown
// (paragraphs, headings, lists, quotes, code, a rule, a table), narrower and
// wider, with a scrollbar that comes, goes and stays; and an area whose lines
// were laid out between the resize and the next frame. The second area is
// right itself when laying all its lines out again changes nothing. Then a text
// read further down, whose top line stays at the top while the lines above it
// break anew. Last, a page that needs the scrollbar only as long as there is none: a picture as
// wide as the area, too high at the full width and not beside the scrollbar.
//
// Runs headless under Xvfb; skips when there is no display.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasWindow.h"
#include "DisplayRequired.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace UltraCanvas;

static int testCount = 0;
static int failCount = 0;

#define TEST(name, condition)                                                 \
    do {                                                                      \
        bool passed = (condition);                                            \
        std::cerr << (passed ? "PASS" : "FAIL") << ": " << name << std::endl; \
        if (!passed) failCount++;                                             \
        testCount++;                                                          \
    } while (0)

#define SKIP_ALL(reason)                                                      \
    do {                                                                      \
        if (UltraCanvas::DisplayTest::DisplayRequired()) {                    \
            std::cerr << "FAIL: a display was required, and " << reason       \
                      << std::endl;                                           \
            return 1;                                                         \
        }                                                                     \
        std::cerr << "SKIP: whole suite (" << reason << ")" << std::endl;     \
        return 0;                                                             \
    } while (0)

namespace {

const int kWindowWidth = 1000;
const int kWindowHeight = 420;

const std::string kSentence =
    "Effects on sound for every application: volume and dynamics, loudness, filters and "
    "equalisers, noise reduction, echo and reverb, modulation, distortion, speed and tempo. ";

struct Sample {
    std::string name;
    std::string text;
    TextAreaEditingMode mode;
    bool wrap;
};

std::vector<Sample> Samples() {
    const std::string blocks = "# A heading that is long enough to need a second line when the area is narrow\n\n" +
                               kSentence + kSentence + "\n\n- " + kSentence + "\n- second\n\n> " + kSentence +
                               "\n\n```\nint code = 1; // " + kSentence + "\n```\n\n---\n\nend\n";
    const std::string table = "| Category | Effects |\n|---|---|\n| **Volume** | " + kSentence + " |\n| Time | Tempo |\n";
    return {
        {"plain text", kSentence + kSentence + "\n\n" + kSentence, TextAreaEditingMode::PlainText, true},
        {"Markdown", blocks, TextAreaEditingMode::MarkdownHybrid, true},
        {"Markdown with a table", kSentence + kSentence + "\n\n" + table + "\n" + kSentence,
         TextAreaEditingMode::MarkdownHybrid, true},
        {"Markdown without word wrap", "Short line\n\n---\n\n" + table + "\nend",
         TextAreaEditingMode::MarkdownHybrid, false},
    };
}

class Area : public UltraCanvasTextArea {
public:
    using UltraCanvasTextArea::UltraCanvasTextArea;
    int TopLine() { return PosToLineColumn(Point2Di(20, static_cast<int>(GetStyle().textPadding) + 2)).lineIndex; }
};

std::shared_ptr<Area> MakeArea(const Sample& sample, const Rect2Df& bounds) {
    auto area = std::make_shared<Area>("Text", bounds.x, bounds.y, bounds.width, bounds.height);
    area->SetShowLineNumbers(false);
    area->SetHighlightCurrentLine(false);
    area->SetText(sample.text);
    area->SetEditingMode(sample.mode);
    area->SetReadOnly(true);
    area->SetWordWrap(sample.wrap);
    area->SetCursorPosition(LineColumnIndex::INVALID);
    return area;
}

// Every third pixel each way: lines broken elsewhere differ in thousands of
// them, and reading one back is slow.
std::vector<Color> Pixels(const std::shared_ptr<UltraCanvasWindow>& window, const Rect2Df& r) {
    std::vector<Color> pixels;
    for (int y = static_cast<int>(r.y); y < static_cast<int>(r.y + r.height); y += 3) {
        for (int x = static_cast<int>(r.x); x < static_cast<int>(r.x + r.width); x += 3) {
            Color px;
            window->GetPixelColor(x, y, px);
            pixels.push_back(px);
        }
    }
    return pixels;
}

// The area alone in the window, drawn once.
std::vector<Color> Shown(const std::shared_ptr<UltraCanvasWindow>& window,
                         const std::shared_ptr<UltraCanvasTextArea>& area, const Rect2Df& r) {
    area->RequestRedraw();
    window->UpdateAndRender();
    return Pixels(window, r);
}

size_t Different(const std::vector<Color>& a, const std::vector<Color>& b) {
    if (a.size() != b.size()) return std::max(a.size(), b.size());
    size_t n = 0;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].r != b[i].r || a[i].g != b[i].g || a[i].b != b[i].b) ++n;
    return n;
}

// The line at the top of the view is there after a resize too.
void TestReadingPlace(const std::shared_ptr<UltraCanvasWindow>& window, TextAreaEditingMode mode,
                      const std::string& name) {
    std::string text;
    for (int i = 0; i < 40; ++i) text += "Paragraph " + std::to_string(i) + ". " + kSentence + "\n\n";
    auto area = MakeArea({name, text, mode, true}, Rect2Df(0, 0, 900, 300));
    window->AddChild(area);
    window->UpdateAndRender();
    area->SetFirstVisibleLine(30);
    window->UpdateAndRender();
    TEST(name + ": line 30 is at the top", area->TopLine() == 30);
    for (int width : {400, 700, 250, 900}) {
        area->SetBounds(Rect2Df(0, 0, static_cast<float>(width), 300));
        area->RequestRedraw();
        window->UpdateAndRender();
        TEST(name + ", " + std::to_string(width) + " wide: line 30 still is", area->TopLine() == 30);
    }
    window->RemoveChild(area);
}

bool IsRed(const std::shared_ptr<UltraCanvasWindow>& window, int x, int y) {
    Color px;
    return window->GetPixelColor(x, y, px) && px.r > 200 && px.g < 60 && px.b < 60;
}

// A square picture that fills the area's width. At the full width it is
// higher than the area, beside a scrollbar it is not: whichever the area
// settles on, the picture has to be there whole, so still a square.
void TestPicture(const std::shared_ptr<UltraCanvasWindow>& window) {
    std::cerr << "\n--- A picture as wide as the area ---" << std::endl;
    std::error_code ec;
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path(ec) / PathFromUtf8("TextAreaResizeWrapTest");
    std::filesystem::create_directories(dir, ec);
    std::ofstream(dir / PathFromUtf8("red.svg"))
        << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"390\" height=\"390\" viewBox=\"0 0 390 390\">"
           "<rect width=\"390\" height=\"390\" fill=\"#ff0000\"/></svg>";

    const Sample sample{"a picture", "![red](red.svg)", TextAreaEditingMode::MarkdownHybrid, true};
    auto area = MakeArea(sample, Rect2Df(0, 0, 700, 400));
    area->SetMarkdownBaseDirectory(PathToUtf8(dir) + "/");
    window->AddChild(area);
    window->UpdateAndRender();
    for (int height : {260, 294, 300, 304, 330}) {
        area->SetBounds(Rect2Df(0, 0, 300, static_cast<float>(height)));
        for (const std::string when : {"", ", drawn again after it was measured"}) {
            if (!when.empty()) area->MeasureContentHeight();
            area->RequestRedraw();
            window->UpdateAndRender();
            // Scrolling may hide the lower end of it, never the right one.
            int wide = 0, high = 0;
            for (int x = 0; x < 300; ++x) wide += IsRed(window, x, 100) ? 1 : 0;
            for (int y = 0; y < height; ++y) high += IsRed(window, 100, y) ? 1 : 0;
            std::cerr << "   " << height << " high: the picture shows " << wide << " x " << high << std::endl;
            TEST("A picture in an area " + std::to_string(height) + " high is not cut off on the right" + when,
                 wide > 200 && wide >= high - 1);
        }
    }
    window->RemoveChild(area);
    std::filesystem::remove_all(dir, ec);
}

} // namespace

int main() {
    std::cerr << "========================================" << std::endl;
    std::cerr << "   TextArea Resize Wrap Suite"            << std::endl;
    std::cerr << "========================================" << std::endl;

    if (!std::getenv("DISPLAY")) SKIP_ALL("no DISPLAY");

    UltraCanvasApplication app;
    if (!app.Initialize("TextAreaResizeWrapTest")) SKIP_ALL("application would not initialise");

    WindowConfig cfg;
    cfg.title = "TextAreaResizeWrapTest";
    cfg.width = kWindowWidth;
    cfg.height = kWindowHeight;
    auto window = CreateWindow(cfg);
    if (!window) SKIP_ALL("window could not be created");
    window->Show();

    struct Resize { std::string name; Size2Df from; Size2Df to; };
    const std::vector<Resize> resizes = {
        {"narrower",                       {900, 400}, {420, 400}},
        {"wider",                          {420, 400}, {900, 400}},
        {"narrower, a scrollbar comes",    {900, 300}, {260, 180}},
        {"wider, the scrollbar goes",      {260, 180}, {900, 400}},
        {"lower only, a scrollbar comes",  {600, 400}, {600, 90}},
        {"higher only, the scrollbar goes",{600, 90},  {600, 400}},
    };

    for (const Sample& sample : Samples()) {
        std::cerr << "\n--- " << sample.name << " ---" << std::endl;
        for (const Resize& resize : resizes) {
            const Rect2Df from(0, 0, resize.from.width, resize.from.height);
            const Rect2Df to(0, 0, resize.to.width, resize.to.height);

            auto fresh = MakeArea(sample, to);
            window->AddChild(fresh);
            const std::vector<Color> want = Shown(window, fresh, to);
            const float wantHeight = fresh->MeasureContentHeight();
            fresh->SetFontSize(fresh->GetStyle().fontStyle.fontSize);   // lays every line out again
            TEST(sample.name + ", at the size of \"" + resize.name + "\": right in its first frame",
                 Different(Shown(window, fresh, to), want) == 0);
            window->RemoveChild(fresh);

            auto resized = MakeArea(sample, from);
            window->AddChild(resized);
            Shown(window, resized, from);
            resized->SetBounds(to);
            const size_t off = Different(Shown(window, resized, to), want);
            if (off) std::cerr << "   " << off << " pixels differ" << std::endl;
            TEST(sample.name + ", " + resize.name + ": looks like an area made at that size", off == 0);
            TEST(sample.name + ", " + resize.name + ": the text is as high as in that area",
                 resized->MeasureContentHeight() == wantHeight);
            window->RemoveChild(resized);
        }

        // Asked for its height between the resize and the frame, the area
        // lays its lines out then; the frame must still find them right.
        const Rect2Df to(0, 0, 420, 400);
        auto fresh = MakeArea(sample, to);
        window->AddChild(fresh);
        const std::vector<Color> want = Shown(window, fresh, to);
        window->RemoveChild(fresh);
        auto measured = MakeArea(sample, Rect2Df(0, 0, 900, 400));
        window->AddChild(measured);
        Shown(window, measured, to);
        measured->SetBounds(to);
        measured->MeasureContentHeight();
        TEST(sample.name + ", measured before it is drawn: looks the same",
             Different(Shown(window, measured, to), want) == 0);
        window->RemoveChild(measured);
    }

    std::cerr << "\n--- The place in the text ---" << std::endl;
    TestReadingPlace(window, TextAreaEditingMode::PlainText, "plain text read further down");
    TestReadingPlace(window, TextAreaEditingMode::MarkdownHybrid, "Markdown read further down");
    TestPicture(window);

    std::cerr << "\n" << (testCount - failCount) << " of " << testCount << " passed" << std::endl;
    return failCount == 0 ? 0 : 1;
}

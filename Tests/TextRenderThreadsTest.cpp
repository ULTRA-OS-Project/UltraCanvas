// Tests/TextRenderThreadsTest.cpp
// Text drawn on several threads at once - the UI thread and the Filer's
// thumbnail workers (a document's first page, a slide, a drawing) - must not
// crash. UltraFiler did on Windows: an access violation in cairo's glyph
// lookup under pango_renderer_draw_layout_line, while thumbnails were made.
// Every render context in the process shared one cache of Pango layouts, so a
// layout made on a worker, with that thread's Pango context and fonts, was
// drawn by the UI thread while the worker used it too, and the other way
// round; Pango objects are not to be shared between threads.
//
// The main thread and four workers each draw the same words, in the same
// fonts, into offscreen contexts of their own, for a few seconds, measuring
// and drawing as a tile and a page do. Passes by finishing. Headless.
//
// "manyfonts": the same in more font files than cairo keeps open. Cairo opens
// at most ten and closes another font's file to open the eleventh - without
// the lock that says a thread is using it. ChatCube crashed so on Windows,
// inside FreeType under pango_layout_get_extents, when the file dialog was
// resized while its thumbnails were made. The first part never leaves six
// files, so it could not see this. The framework lets one thread at a time
// into the text engine (TextEngineLock); without it this part and the next
// crashed in every run, and "svgtext" in every second one.
//
// "endingthreads": workers that draw once and end, as a closed dialog's do. A
// thread's Pango font map goes with the thread, and its fonts' files with it.
//
// "svgtext": drawings with text in them, which librsvg draws through the same
// Pango and cairo without the framework's text calls.
//
// "contexts": eight threads make and destroy contexts and do nothing else. Every
// context adds itself to one list of live contexts and takes itself off
// again; the list had no lock, so two threads grew and shrank it at once and
// the heap was corrupted - this test aborted in malloc now and then, on CI
// too ("malloc(): unaligned tcache chunk detected"). Unlocked, this part
// aborted in about every second run of six seconds.
//
// With a part's name as the argument, that part alone runs.
//
// What a build cannot do is skipped: everything where there is no offscreen
// context, "svgtext" where no SVG is read. ULTRACANVAS_TEST_TEXT_RENDER_REQUIRED
// in the environment makes that a failure - CI sets it, where a skip would
// look like a pass.
// Author: UltraCanvas Framework

#include "UltraCanvasApplication.h"     // RegisterBundledFontsWithoutApplication
#include "UltraCanvasImage.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasRenderContext.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace UltraCanvas;

namespace {

const char* const kWords[] = {
    "Release", "reviews", "docs", "export", "Xara", "Image", "code source",
    "Quarterly Review", "October 2026", "Fixture Heading", "word-shapes.docx",
    "The quick brown fox jumps over the lazy dog", "Ünïcödé ÄÖÜ ß",
};
const char* const kFamilies[] = {"Sans", "Serif", "Monospace"};

// Draws every word in every family at a few sizes, measuring each first, as a
// tile's caption and a page's paragraph do. False when no context could be made.
bool DrawRound(int round) {
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(320, 240), nullptr);
    if (!ctx) return false;
    for (const char* family : kFamilies) {
        for (int size = 9; size <= 15; size += 3) {
            ctx->SetFontFace(family, (round & 1) ? FontWeight::Bold : FontWeight::Normal, FontSlant::Normal);
            ctx->SetFontSize(size);
            for (const char* word : kWords) {
                const Size2Di dims = ctx->GetTextLineDimensions(word);
                ctx->DrawText(word, Point2Dd(4.5 + (round % 7), 4.0 + dims.height));
            }
        }
    }
    return true;
}

// Each of the bundled families in each weight and slant it has a file for:
// over a dozen files. The sizes differ from round to round, so cairo finds no
// glyph measured already and goes to the font file for each.
bool DrawManyFontsRound(int round) {
    static const char* const families[] = {"Ubuntu", "Ubuntu Mono", "Inter", "Manrope", "Sans", "Serif"};
    static const FontWeight weights[] = {FontWeight::Light, FontWeight::Normal, FontWeight::Bold};
    static const FontSlant slants[] = {FontSlant::Normal, FontSlant::Italic};
    std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(320, 240), nullptr);
    if (!ctx) return false;
    for (const char* family : families) {
        for (FontWeight weight : weights) {
            for (FontSlant slant : slants) {
                ctx->SetFontFace(family, weight, slant);
                ctx->SetFontSize(8.0f + static_cast<float>(round % 97) * 0.125f);
                const char* word = kWords[round % std::size(kWords)];
                const Size2Di dims = ctx->GetTextLineDimensions(word);
                ctx->DrawText(word, Point2Dd(4.0, 4.0 + dims.height));
            }
        }
    }
    return true;
}

// `draw` on the calling thread and four workers at once, for `seconds`. A
// worker ends after `roundsPerThread` rounds and another takes its place;
// 0 keeps the four to the end.
bool DrawOnFiveThreads(const char* what, int seconds, int roundsPerThread, const std::function<bool(int)>& draw) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    std::atomic<long> rounds{0};
    std::atomic<bool> failed{false};
    auto drawUntil = [&](int first, int limit) {
        for (int round = first; std::chrono::steady_clock::now() < until && (limit == 0 || round < first + limit);
             ++round) {
            if (!draw(round)) { failed = true; return; }
            ++rounds;
        }
    };
    std::vector<std::thread> workers;
    for (int t = 0; t < 4; ++t) {
        workers.emplace_back([&, t] {
            if (roundsPerThread == 0) { drawUntil(t * 23, 0); return; }
            for (int n = t * 23; std::chrono::steady_clock::now() < until && !failed; n += roundsPerThread)
                std::thread([&, n] { drawUntil(n, roundsPerThread); }).join();
        });
    }
    // The main thread draws too, as the UI thread does while the workers run.
    drawUntil(100, 0);
    for (std::thread& w : workers) w.join();
    std::cout << "  " << what << ": " << rounds.load() << " rounds on 5 threads at once\n";
    if (failed) std::cout << "FAIL: " << what << ": a round could not be drawn\n";
    return !failed;
}

// A drawing with a line of text in each bundled family, rasterised anew at a
// size of its own per round.
std::string WriteSvgWithText() {
    const std::filesystem::path file = std::filesystem::temp_directory_path() / "uc-text-render-threads.svg";
    std::ofstream out(file, std::ios::binary);
    out << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320\" height=\"240\">";
    int y = 16;
    for (const char* family : {"Ubuntu", "Ubuntu Mono", "Inter", "Manrope"}) {
        for (const char* style : {"", " font-weight=\"bold\"", " font-style=\"italic\"",
                                  " font-weight=\"bold\" font-style=\"italic\""}) {
            out << "<text x=\"4\" y=\"" << y << "\" font-size=\"12\" font-family=\"" << family << "\"" << style
                << ">Quarterly Review</text>";
            y += 14;
        }
    }
    out << "</svg>";
    return out.good() ? PathToUtf8(file) : std::string();
}

} // namespace

int main(int argc, char** argv) {
    std::cout << "TextRenderThreadsTest\n";
    const std::string only = argc > 1 ? argv[1] : "";
    auto runs = [&only](const char* part) { return only.empty() || only == part; };
    const bool required = std::getenv("ULTRACANVAS_TEST_TEXT_RENDER_REQUIRED") != nullptr;
    // The bundled fonts, so that there are more files than ten on any machine.
    const int bundled = RegisterBundledFontsWithoutApplication();
    if (!DrawRound(0)) {
        std::cout << (required ? "FAIL" : "SKIP") << ": no offscreen render context in this build\n";
        return required ? 1 : 0;
    }
    if (bundled <= 10) {
        // Run away from the build's fonts it passed with the crash still in.
        std::cout << "FAIL: " << bundled << " bundled fonts found; this test needs more than the ten cairo keeps open\n";
        return 1;
    }

    if (runs("samefonts") && !DrawOnFiveThreads("samefonts", 3, 0, DrawRound)) return 1;
    if (runs("manyfonts") && !DrawOnFiveThreads("manyfonts", 3, 0, DrawManyFontsRound)) return 1;
    if (runs("endingthreads") && !DrawOnFiveThreads("endingthreads", 3, 2, DrawManyFontsRound)) return 1;
    if (runs("svgtext")) {
        const std::string svg = WriteSvgWithText();
        if (svg.empty()) {
            std::cout << "FAIL: svgtext: the drawing could not be written\n";
            return 1;
        }
        const auto image = UCImage::Load(svg, true);
        const bool readable = image && image->IsValid() && image->CreatePixmap(64, 48, ImageFitMode::Fill);
        bool drawn = true;
        if (readable) {
            drawn = DrawOnFiveThreads("svgtext", 3, 0, [&svg](int round) {
                // Every third round is a window's labels.
                if (round % 3 == 0) return DrawManyFontsRound(round);
                const auto picture = UCImage::Load(svg, true);
                const int width = 160 + round % 160;
                return picture && picture->CreatePixmap(width, width * 3 / 4, ImageFitMode::Fill) != nullptr;
            });
        } else {
            std::cout << (required ? "FAIL: svgtext" : "  svgtext: skipped") << ", this build reads no SVG\n";
            drawn = !required;
        }
        std::error_code ignored;
        std::filesystem::remove(PathFromUtf8(svg), ignored);
        if (!drawn) return 1;
    }
    if (!runs("contexts")) return 0;

    // Contexts made and destroyed, nothing drawn: the list of live contexts
    // is all these threads share.
    std::atomic<bool> failed{false};
    const auto churnUntil = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    std::atomic<long> made{0};
    std::vector<std::thread> churners;
    for (int t = 0; t < 8; ++t) {
        churners.emplace_back([&] {
            while (std::chrono::steady_clock::now() < churnUntil) {
                std::unique_ptr<IRenderContext> ctx = CreateRenderContext(Size2Di(16, 16), nullptr);
                if (!ctx) { failed = true; return; }
                ++made;
            }
        });
    }
    for (std::thread& c : churners) c.join();
    std::cout << "  " << made.load() << " contexts made and destroyed on 8 threads at once\n";
    if (failed) {
        std::cout << "FAIL: a render context could not be made\n";
        return 1;
    }
    std::cout << "All passed\n";
    return 0;
}

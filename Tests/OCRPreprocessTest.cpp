// Tests/OCRPreprocessTest.cpp
// OCRConfig::preprocess - a page put right before it is read - on the demo
// picture (media/images/OCR-demo.png) spoilt in the three ways it is for:
// turned, in shadow, and full of specks.
//
// For each, the page is read with the setting on and with it off, and compared
// with what was read from the picture as it is. And a page that nothing is
// wrong with must be read exactly as without it, boxes and all.
// Author: UltraCanvas Framework

#include "PixelFX/PixelFX.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasOCRPlugin.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace UltraCanvas;

namespace {

int g_failures = 0;

void Check(bool condition, const std::string& what) {
    std::cout << (condition ? "  [ OK ] " : "  [FAIL] ") << what << std::endl;
    if (!condition) ++g_failures;
}

OCRResult Read(const vips::VImage& image, bool preprocess) {
    OCRConfig config;
    config.languages = {"eng"};
    config.preprocess = preprocess;
    UltraCanvasOCR ocr(config);
    return ocr.RecognizeImage(image);
}

// The letters and digits: whether "image…" was read with one sign or three
// dots is not what this is about.
std::string Letters(const std::string& text) {
    std::string letters;
    for (const char c : text) {
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) letters += c;
    }
    return letters;
}

// How many of `wanted`'s words of four letters or more `result` has too, in
// percent.
int WordsFound(const OCRResult& wanted, const OCRResult& result) {
    std::vector<std::string> have;
    for (const OCRWord& word : result.words) have.push_back(Letters(word.text));
    int count = 0, found = 0;
    for (const OCRWord& word : wanted.words) {
        const std::string letters = Letters(word.text);
        if (letters.size() < 4) continue;
        ++count;
        const auto at = std::find(have.begin(), have.end(), letters);
        if (at == have.end()) continue;
        ++found;
        have.erase(at);
    }
    return count ? found * 100 / count : 0;
}

std::string Percent(int value) { return std::to_string(value) + "%"; }

const OCRWord* WordNamed(const OCRResult& result, const std::string& text) {
    for (const OCRWord& word : result.words) {
        if (word.text == text) return &word;
    }
    return nullptr;
}

}  // namespace

int main() {
    std::cout << "OCR page preparation tests\n==========================\n";
    if (!UCImageRaster::InitializeImageSubsysterm("OCRPreprocessTest")) return 1;

    try {
        vips::VImage page = PixelFX::FileIO::Load(std::string(UC_MEDIA_DIR) + "/images/OCR-demo.png");
        if (page.has_alpha()) {
            page = page.flatten(vips::VImage::option()->set("background", 255.0));
        }
        page = page.colourspace(VIPS_INTERPRETATION_B_W).cast(VIPS_FORMAT_UCHAR).copy_memory();
        const int w = page.width(), h = page.height();

        std::cout << "\nA clean page\n";
        const OCRResult plain = Read(page, false);
        // Tried rather than asked for: Tesseract also finds its own folder.
        if (!plain.Ok() && plain.error.find("traineddata") != std::string::npos) {
            std::cout << "SKIPPED: no English recognition data is installed\n";
            return 77;
        }
        const OCRResult clean = Read(page, true);
        Check(plain.Ok() && plain.words.size() > 10,
              "is read (" + std::to_string(plain.words.size()) + " words)");
        bool same = clean.plainText == plain.plainText && clean.words.size() == plain.words.size();
        for (size_t i = 0; same && i < plain.words.size(); ++i) {
            same = plain.words[i].box.x == clean.words[i].box.x &&
                   plain.words[i].box.y == clean.words[i].box.y &&
                   plain.words[i].box.width == clean.words[i].box.width;
        }
        Check(same, "exactly as without preparation");

        std::cout << "\nTurned clockwise by 9 degrees\n";
        const double degrees = 9.0;
        const vips::VImage turned =
            page.rotate(degrees, vips::VImage::option()->set("background", 255.0))
                .cast(VIPS_FORMAT_UCHAR);
        const OCRResult askew = Read(turned, true);
        const int with = WordsFound(plain, askew), without = WordsFound(plain, Read(turned, false));
        Check(with >= 90 && with > without,
              Percent(with) + " of the words, " + Percent(without) + " without");
        Check(!askew.lines.empty() && std::abs(askew.lines.front().baselineAngleDeg - degrees) < 0.5,
              "its lines say how far they are turned");

        // Where a word is: in the picture passed in, not in the one turned
        // back to read it.
        const double turn = degrees * 3.14159265358979 / 180.0;
        int placed = 0, looked = 0;
        for (const OCRWord& word : plain.words) {
            const OCRWord* again = word.text.size() >= 5 ? WordNamed(askew, word.text) : nullptr;
            if (!again || WordNamed(plain, word.text) != &word) continue;
            const double dx = word.box.x + word.box.width / 2.0 - w / 2.0;
            const double dy = word.box.y + word.box.height / 2.0 - h / 2.0;
            const double x = turned.width() / 2.0 + dx * std::cos(turn) - dy * std::sin(turn);
            const double y = turned.height() / 2.0 + dx * std::sin(turn) + dy * std::cos(turn);
            ++looked;
            placed += std::abs(again->box.x + again->box.width / 2.0 - x) < 6 &&
                      std::abs(again->box.y + again->box.height / 2.0 - y) < 6;
        }
        Check(looked >= 3 && placed * 10 >= looked * 9,
              "and its words are where they are on the turned page (" + std::to_string(placed) +
                  " of " + std::to_string(looked) + ")");

        std::cout << "\nA shadow across it\n";
        // From full light on the right, where nothing is printed, to a quarter
        // of it on the left, where the lines begin.
        const vips::VImage across = vips::VImage::xyz(w, h)
                                        .extract_band(0)
                                        .linear(-1.0 / w, 1.0);
        const vips::VImage light = (across * across).linear(-0.75, 1.0);
        const vips::VImage shaded = (page * light).cast(VIPS_FORMAT_UCHAR);
        const int lit = WordsFound(plain, Read(shaded, true));
        const int dark = WordsFound(plain, Read(shaded, false));
        Check(lit >= 90 && lit > dark + 30, Percent(lit) + " of the words, " + Percent(dark) + " without");

        std::cout << "\nSpecks all over it\n";
        std::vector<uint8_t> pixels(static_cast<size_t>(w) * h, 255);
        uint32_t state = 88172645u;
        const auto next = [&state](int limit) {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return static_cast<int>(state % static_cast<uint32_t>(limit));
        };
        for (int i = w * h / 250; i > 0; --i) {
            const int x = next(w - 1), y = next(h - 1);
            for (int dy = 0; dy < 2; ++dy) {
                for (int dx = 0; dx < 2; ++dx) {
                    pixels[static_cast<size_t>(y + dy) * w + x + dx] = 20;
                }
            }
        }
        const vips::VImage specks =
            vips::VImage::new_from_memory(pixels.data(), pixels.size(), w, h, 1, VIPS_FORMAT_UCHAR);
        const vips::VImage dirty = (specks < 128).ifthenelse(specks, page);
        const int swept = WordsFound(plain, Read(dirty, true));
        const int unswept = WordsFound(plain, Read(dirty, false));
        Check(swept > unswept && swept >= 50,
              Percent(swept) + " of the words, " + Percent(unswept) + " without");

        std::cout << "\nA box of colour\n";
        // The page under a dark heading with white print, which is no shadow.
        const vips::VImage heading = page.extract_area(0, 0, w, h / 3).invert().linear(0.6, 90.0);
        const vips::VImage boxed = page.insert(heading.cast(VIPS_FORMAT_UCHAR), 0, 0);
        const int kept = WordsFound(plain, Read(boxed, true));
        const int before = WordsFound(plain, Read(boxed, false));
        Check(kept >= before, "is not taken for one: " + Percent(kept) + " of the words, " +
                                  Percent(before) + " without");
    } catch (const std::exception& e) {
        std::cout << "[FAIL] " << e.what() << "\n";
        ++g_failures;
    }

    std::cout << "\n" << (g_failures ? std::to_string(g_failures) + " test(s) FAILED\n"
                                     : std::string("All OCR page preparation tests passed.\n"));
    return g_failures ? 1 : 0;
}

// OCRPagePreparation.cpp
// Straightens a page, takes a shadow off it and removes specks before it is
// recognised, each only where it is needed. See the header.
// Author: UltraCanvas Framework

#include "OCRPagePreparation.h"

#if defined(ULTRACANVAS_OCR_SUPPORT) && defined(ULTRACANVAS_OCR_TESSERACT_SUPPORT)

#if defined(__APPLE__)
#include <allheaders.h>
#else
#include <leptonica/allheaders.h>
#endif

#include "PixelFX/PixelFX.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <vector>

namespace UltraCanvas {

namespace {

constexpr double kPi = 3.14159265358979323846;

// A page smaller than this is a word or a button, not a page.
constexpr int kSmallestPage = 200;

// Turned less than this, Tesseract follows the lines by itself.
constexpr double kLeastAngle = 0.3;

// Black and white from grey, at a shade no paper and every print is beyond.
constexpr int kInkBelow = 150;

}  // namespace

PreparedPage::PreparedPage(Pix* page) {
    if (!page) return;
    width = pixGetWidth(page);
    height = pixGetHeight(page);
    if (width < kSmallestPage || height < kSmallestPage) return;

    Pix* grey = pixConvertTo8(page, 0);
    if (!grey) return;
    prepared = grey;

    // The shadow first: the other two look at black and white, and a shadow
    // dark enough is black.
    EvenOutShadow();
    RemoveSpecks();
    Straighten();

    // Nothing was wrong with it: it is read as it came, in its own colours.
    if (!changed) pixDestroy(&prepared);
}

PreparedPage::~PreparedPage() { pixDestroy(&prepared); }

void PreparedPage::Replace(Pix* with) {
    if (!with) return;
    // Tesseract goes by the resolution, which not every step keeps.
    pixCopyResolution(with, prepared);
    pixDestroy(&prepared);
    prepared = with;
    changed = true;
}

void PreparedPage::EvenOutShadow() {
    // How light the paper is, for every 10 by 15 pixels.
    Pix* paper = nullptr;
    if (pixGetBackgroundGrayMap(prepared, nullptr, 10, 15, 60, 40, &paper) != 0 || !paper) {
        pixDestroy(&paper);
        return;
    }
    const int w = pixGetWidth(paper), h = pixGetHeight(paper);
    std::vector<int> shades(static_cast<size_t>(w) * h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            l_uint32 value = 0;
            pixGetPixel(paper, x, y, &value);
            shades[static_cast<size_t>(y) * w + x] = static_cast<int>(value);
        }
    }
    pixDestroy(&paper);

    // A shadow comes gradually. A box printed in colour ends at an edge, and
    // evening that out would take white print on it away.
    std::vector<int> steps;
    steps.reserve(shades.size() * 2);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y) * w + x;
            if (x + 1 < w) steps.push_back(std::abs(shades[i] - shades[i + 1]));
            if (y + 1 < h) steps.push_back(std::abs(shades[i] - shades[i + w]));
        }
    }
    if (steps.empty()) return;
    const auto rank = [](std::vector<int>& values, double part) {
        const size_t at = static_cast<size_t>(part * static_cast<double>(values.size() - 1));
        std::nth_element(values.begin(), values.begin() + at, values.end());
        return values[at];
    };
    const int darkest = rank(shades, 0.05), lightest = rank(shades, 0.95);
    if (lightest - darkest <= 40 || rank(steps, 0.995) > 16) return;

    Replace(pixBackgroundNorm(prepared, nullptr, nullptr, 10, 15, 60, 40, 230, 2, 1));
}

void PreparedPage::RemoveSpecks() {
    Pix* ink = pixConvertTo1(prepared, kInkBelow);
    // Whatever is three pixels long either way is print, or may be.
    Pix* print = ink ? pixSelectBySize(ink, 3, 3, 8, L_SELECT_IF_EITHER, L_SELECT_IF_GTE, nullptr)
                     : nullptr;
    l_int32 pieces = 0, printed = 0;
    if (print && pixCountConnComp(ink, 8, &pieces) == 0 &&
        pixCountConnComp(print, 8, &printed) == 0) {
        // A few are the full stops of small print. Only when there are more of
        // them than of everything else are they dirt.
        const l_int32 specks = pieces - printed;
        if (specks > 50 && specks > printed) {
            Pix* dirt = pixXor(nullptr, ink, print);
            // With the grey rim around each.
            Pix* wide = dirt ? pixDilateBrick(nullptr, dirt, 3, 3) : nullptr;
            Pix* cleaned = wide ? pixCopy(nullptr, prepared) : nullptr;
            if (cleaned) {
                l_uint32 paper = 255;
                pixGetRankValue(prepared, 4, 0.5f, &paper);
                pixSetMasked(cleaned, wide, paper);
                Replace(cleaned);
            }
            pixDestroy(&wide);
            pixDestroy(&dirt);
        }
    }
    pixDestroy(&print);
    pixDestroy(&ink);
}

void PreparedPage::Straighten() {
    // The same look at the page as a scanner takes (PixelFX::Page): on small
    // print it is surer than Leptonica's own, which works on a quarter of it.
    const int w = pixGetWidth(prepared), h = pixGetHeight(prepared);
    std::vector<uint8_t> grey(static_cast<size_t>(w) * h);
    const l_uint32* data = pixGetData(prepared);
    const int perLine = pixGetWpl(prepared);
    for (int y = 0; y < h; ++y) {
        const l_uint32* line = data + static_cast<size_t>(y) * perLine;
        for (int x = 0; x < w; ++x) {
            grey[static_cast<size_t>(y) * w + x] = static_cast<uint8_t>(GET_DATA_BYTE(line, x));
        }
    }
    PixelFX::Page::Skew skew;
    try {
        const vips::VImage page = vips::VImage::new_from_memory(grey.data(), grey.size(), w, h, 1,
                                                                VIPS_FORMAT_UCHAR);
        skew = PixelFX::Page::FindSkew(PixelFX::PFXImage(page));
    } catch (const std::exception&) {
        return;     // read as it lies
    }
    if (!skew.found || std::abs(skew.angle) < kLeastAngle) return;

    // With the size given, the page grows so that no corner is cut off.
    Pix* turned = pixRotate(prepared, static_cast<l_float32>(-skew.angle * kPi / 180.0),
                            L_ROTATE_AREA_MAP, L_BRING_IN_WHITE, width, height);
    if (!turned) return;
    Replace(turned);
    angle = static_cast<float>(skew.angle);
}

Rect2Di PreparedPage::ToOriginal(const Rect2Di& found) const {
    if (!prepared || angle == 0.0f) return found;
    // Both pictures have the same middle.
    const double turn = angle * kPi / 180.0;
    const double c = std::cos(turn), s = std::sin(turn);
    const double fromX = pixGetWidth(prepared) / 2.0, fromY = pixGetHeight(prepared) / 2.0;
    double left = width, top = height, right = 0.0, bottom = 0.0;
    for (const int x : {found.x, found.x + found.width}) {
        for (const int y : {found.y, found.y + found.height}) {
            const double dx = x - fromX, dy = y - fromY;
            const double atX = width / 2.0 + dx * c - dy * s;
            const double atY = height / 2.0 + dx * s + dy * c;
            left = std::min(left, atX);
            right = std::max(right, atX);
            top = std::min(top, atY);
            bottom = std::max(bottom, atY);
        }
    }
    const int x1 = std::clamp(static_cast<int>(std::floor(left)), 0, width);
    const int y1 = std::clamp(static_cast<int>(std::floor(top)), 0, height);
    const int x2 = std::clamp(static_cast<int>(std::ceil(right)), x1, width);
    const int y2 = std::clamp(static_cast<int>(std::ceil(bottom)), y1, height);
    return Rect2Di(x1, y1, x2 - x1, y2 - y1);
}

}  // namespace UltraCanvas

#endif

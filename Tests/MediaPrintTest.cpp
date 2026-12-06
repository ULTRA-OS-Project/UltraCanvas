// Tests/MediaPrintTest.cpp
// Printing what the Media Viewer shows (UltraCanvasMediaPrint.h), without a
// printer: where a picture lands on its page, the PDF made of it, the picture
// as a page to draw for a printer that cannot read the PDF, and a PDF's pages
// drawn for such a printer.
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasMediaPrint.h"
#include "UltraCanvasImage.h"
#include "DataFormats/UltraCanvasVectorStorage.h"

#include <cmath>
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

bool Near(double a, double b, double tolerance = 0.5) { return std::fabs(a - b) <= tolerance; }

// A `width` x `height` picture, red, its left column blue - so a turn shows.
PrintablePicture RedPicture(int width, int height) {
    PrintablePicture picture;
    picture.width = width;
    picture.height = height;
    picture.rgba.resize(static_cast<size_t>(width) * height * 4);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t* p = picture.rgba.data() + (static_cast<size_t>(y) * width + x) * 4;
            p[0] = x == 0 ? 0 : 220;
            p[1] = 0;
            p[2] = x == 0 ? 220 : 0;
            p[3] = 255;
        }
    }
    return picture;
}

// A target like a Windows printer DC: pages reach it only as images.
class RecordingTarget : public IPrintPageTarget {
public:
    RecordingTarget(int width, int height, int dpi) : widthDots(width), heightDots(height), dpiValue(dpi) {}

    IOPrintPageMetrics GetMetrics() const override {
        IOPrintPageMetrics m;
        m.widthDots = widthDots;
        m.heightDots = heightDots;
        m.dpiX = m.dpiY = dpiValue;
        return m;
    }
    bool DrawImage(const uint8_t* pixels, int width, int height, const IOPrintRect& dest) override {
        ++images;
        lastWidth = width;
        lastHeight = height;
        lastDest = dest;
        redPixels = 0;
        for (long i = 0; i < static_cast<long>(width) * height; ++i) {
            const uint8_t* p = pixels + i * 4;
            if (p[0] > 150 && p[1] < 80 && p[2] < 80) ++redPixels;
        }
        firstPixel.assign(pixels, pixels + 4);
        return true;
    }
    bool DrawTextLine(const std::string&, int, int, int) override { return true; }
    int MeasureTextWidth(const std::string& text, int pixelHeight) const override {
        return static_cast<int>(text.size()) * pixelHeight / 2;
    }
    int GetLineHeight(int pixelHeight) const override { return pixelHeight; }
    int GetAscent(int pixelHeight) const override { return pixelHeight * 4 / 5; }

    int images = 0;
    int lastWidth = 0, lastHeight = 0;
    long redPixels = 0;
    std::vector<uint8_t> firstPixel;
    IOPrintRect lastDest;

private:
    int widthDots, heightDots, dpiValue;
};

constexpr double kA4W = 21000 * 72.0 / 2540.0;   // 595.3 pt
constexpr double kA4H = 29700 * 72.0 / 2540.0;   // 841.9 pt
constexpr double kMargin = 10.0 * 72.0 / 25.4;   // 28.3 pt

void TestLayout() {
    std::cout << "Layout on the page\n";
    IOPageSetup a4;   // A4, portrait, no margins given

    const PicturePrintLayout wide = LayoutPictureOnPage(400, 200, a4);
    Check(Near(wide.pageWidthPt, kA4H) && Near(wide.pageHeightPt, kA4W),
          "a landscape picture turns an A4 sheet on its side");
    Check(Near(wide.width, kA4H - 2 * kMargin) && Near(wide.height, (kA4H - 2 * kMargin) / 2),
          "... and fills its width inside 10 mm margins");
    Check(Near(wide.x, kMargin) && Near(wide.y + wide.height / 2, kA4W / 2),
          "... centred");

    IOPageSetup sideways = a4;
    sideways.orientation = IOPrintOrientation::Landscape;
    const PicturePrintLayout tall = LayoutPictureOnPage(200, 400, sideways);
    Check(Near(tall.pageWidthPt, kA4W) && Near(tall.pageHeightPt, kA4H),
          "a portrait picture stands the sheet upright, whatever the orientation option");

    IOPageSetup borderless = a4;
    borderless.borderless = true;
    const PicturePrintLayout full = LayoutPictureOnPage(kA4W, kA4H, borderless);
    Check(Near(full.x, 0) && Near(full.y, 0) && Near(full.width, kA4W) && Near(full.height, kA4H),
          "borderless: an A4-shaped picture covers the sheet");

    IOPageSetup letter;
    letter.paperSize = IOPaperSize::Letter;
    letter.margins.leftHundredthsMM = letter.margins.rightHundredthsMM = 2540;
    letter.margins.topHundredthsMM = letter.margins.bottomHundredthsMM = 2540;
    const PicturePrintLayout square = LayoutPictureOnPage(100, 100, letter);
    Check(Near(square.pageWidthPt, 612, 1) && Near(square.pageHeightPt, 792, 1),
          "Letter paper is used as chosen");
    Check(Near(square.width, 612 - 144, 1) && Near(square.height, square.width),
          "... with the page setup's own margins (1 inch)");

    IOPrintOptions options;
    options.page.orientation = IOPrintOrientation::Landscape;
    PrepareOptionsForPicture(options);
    Check(options.page.orientation == IOPrintOrientation::Portrait,
          "the job goes Portrait: the PDF's page already lies the picture's way");
}

std::vector<uint8_t> TestPdf() {
    std::cout << "The PDF\n";
    std::vector<uint8_t> pdf;
    std::string error;
    IOPageSetup a4;
    Check(MakePicturePrintPdf(RedPicture(400, 200), a4, pdf, error), "a picture makes a PDF (" + error + ")");
    Check(pdf.size() > 4 && std::string(pdf.begin(), pdf.begin() + 4) == "%PDF", "... that is a PDF");

    PrintablePicture empty;
    std::vector<uint8_t> none;
    Check(!MakePicturePrintPdf(empty, a4, none, error) && !error.empty(), "no picture, no PDF, and why");

    PrintablePicture drawing;
    auto document = std::make_shared<VectorStorage::VectorDocument>();
    document->Size = Size2Dd(300, 100);
    drawing.drawing = document;
    std::vector<uint8_t> drawingPdf;
    error.clear();
    Check(MakePicturePrintPdf(drawing, a4, drawingPdf, error) && drawingPdf.size() > 4,
          "a drawing makes a PDF too (" + error + ")");
    return pdf;
}

void TestPicturePages() {
    std::cout << "The picture as a page to draw\n";
    // A portrait sheet at 100 dpi: 800 x 1100 printable dots.
    RecordingTarget target(800, 1100, 100);
    auto pages = CreatePicturePrintPages(RedPicture(400, 200));
    Check(pages != nullptr, "a picture gives a page source");
    if (!pages) return;
    const IODeviceResult prepared = pages->Prepare(target);
    Check(prepared.success, "it prepares (" + prepared.message + ")");
    Check(pages->GetPageCount() == 1, "one page");
    Check(pages->DrawPage(0, target).success && target.images == 1, "it draws");
    Check(target.lastWidth == 200 && target.lastHeight == 400,
          "a landscape picture on a portrait sheet is turned a quarter");
    Check(target.lastDest.height == 1100 || target.lastDest.width == 800,
          "... and fills the printable area");
    // Turned clockwise, the blue left column becomes the top row.
    Check(target.firstPixel.size() == 4 && target.firstPixel[2] > 150 && target.firstPixel[0] < 80,
          "... clockwise");

    RecordingTarget wideTarget(1100, 800, 100);
    auto upright = CreatePicturePrintPages(RedPicture(400, 200));
    upright->Prepare(wideTarget);
    upright->DrawPage(0, wideTarget);
    Check(wideTarget.lastWidth == 400 && wideTarget.lastHeight == 200,
          "on a landscape sheet it is not turned");

    PrintablePicture empty;
    Check(CreatePicturePrintPages(empty) == nullptr, "no picture, no page source");
}

void TestPdfPages(const std::vector<uint8_t>& pdf) {
    std::cout << "A PDF's pages, drawn\n";
    std::string error;
    auto pages = CreatePdfPrintPages(pdf, error);
    if (!pages) {
        std::cout << "  [SKIP] no PDF engine in this build (" << error << ")\n";
        return;
    }
    RecordingTarget target(800, 1100, 100);
    const IODeviceResult prepared = pages->Prepare(target);
    Check(prepared.success && pages->GetPageCount() == 1, "the picture's PDF has one page");
    Check(pages->DrawPage(0, target).success && target.images == 1, "it draws");
    Check(target.lastHeight > target.lastWidth,
          "its landscape page is turned onto the portrait sheet");
    Check(target.redPixels > static_cast<long>(target.lastWidth) * target.lastHeight / 2,
          "the picture is on it");
    Check(!target.firstPixel.empty() && target.firstPixel[0] > 245 && target.firstPixel[1] > 245,
          "the page's paper is white");

    std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'a', ' ', 'P', 'D', 'F'};
    std::string junkError;
    Check(CreatePdfPrintPages(junk, junkError) == nullptr && !junkError.empty(), "bytes that are no PDF are refused");
}

} // namespace

int main() {
    UCImageRaster::InitializeImageSubsysterm("MediaPrintTest");
    TestLayout();
    const std::vector<uint8_t> pdf = TestPdf();
    TestPicturePages();
    TestPdfPages(pdf);
    std::cout << (g_failures == 0 ? "All media print checks passed\n" : "Media print checks FAILED\n");
    return g_failures == 0 ? 0 : 1;
}

// Tests/MediaPrintTest.cpp
// Printing what the Media Viewer shows (UltraCanvasMediaPrint.h), without a
// printer: where a picture lands on its page, the PDF made of it, the picture
// as a page to draw for a printer that cannot read the PDF, and a PDF's pages
// drawn for such a printer.
// Version: 1.2.0 - a password-protected PDF printed from its file: refused for want of the
//                  password (PrintNeedsPassword), and with it its pages drawn without one
// Version: 1.1.0 - a PDF's pages drawn into a new one (MakeDrawnPagesPdf), a file's
//                  printable kind (ClassifyPrintableFile), a picture file read for
//                  printing, shrunk to its limit (LoadPrintablePicture)
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasMediaPrint.h"
#include "UltraCanvasImage.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraCanvasFileLoader.h"
#ifdef ULTRACANVAS_PLUGIN_PDF
#include "Plugins/Documents/UltraCanvasPDF.h"
#endif

#include <filesystem>

#include <algorithm>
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

void TestDrawnPagesPdf(const std::vector<uint8_t>& pdf) {
    std::cout << "A PDF's pages drawn into a new PDF\n";
#ifdef ULTRACANVAS_PLUGIN_PDF
    auto source = PDFEngineFactory::Create();
    if (!source || !source->OpenFromBytes(pdf)) {
        std::cout << "  [SKIP] no PDF engine in this build\n";
        return;
    }
    std::vector<uint8_t> drawn;
    std::string error;
    Check(MakeDrawnPagesPdf(*source, drawn, error, 72), "the open document's pages make a PDF (" + error + ")");
    auto reopened = PDFEngineFactory::Create();
    Check(reopened && reopened->OpenFromBytes(drawn), "... that opens, without a password");
    if (!reopened || !reopened->IsOpen()) return;
    Check(reopened->GetPageCount() == 1, "... with the one page");
    const PDFPageInfo info = reopened->GetPageInfo(1);
    Check(Near(info.widthPt, kA4H, 1.5) && Near(info.heightPt, kA4W, 1.5),
          "... at the page's own size (A4, on its side)");

    auto pages = CreatePdfPrintPages(drawn, error);
    RecordingTarget target(1100, 800, 100);
    Check(pages && pages->Prepare(target).success && pages->DrawPage(0, target).success,
          "its page draws for a printer that cannot read PDF");
    Check(target.redPixels > static_cast<long>(target.lastWidth) * target.lastHeight / 2,
          "... and the picture is on it");

    auto unopened = PDFEngineFactory::Create();
    std::vector<uint8_t> none;
    std::string noneError;
    Check(unopened && !MakeDrawnPagesPdf(*unopened, none, noneError) && !noneError.empty(),
          "a document with no pages makes no PDF, and says why");
#else
    (void)pdf;
    std::cout << "  [SKIP] no PDF engine in this build\n";
#endif
}

void TestClassify() {
    std::cout << "A file's printable kind\n";
    Check(ClassifyPrintableFile("report.pdf") == PrintableFileKind::Pdf, "a PDF");
    Check(ClassifyPrintableFile("/home/me/Letter.DOCX") == PrintableFileKind::WordDocument,
          "a Word document, whatever the case of its extension");
    Check(ClassifyPrintableFile("notes.odt") == PrintableFileKind::WordDocument, "an OpenDocument text");
    Check(ClassifyPrintableFile("deck.pptx") == PrintableFileKind::Presentation &&
          ClassifyPrintableFile("deck.odp") == PrintableFileKind::Presentation,
          "a deck");
    Check(ClassifyPrintableFile("photo.png") == PrintableFileKind::Picture &&
          ClassifyPrintableFile("photo.jpg") == PrintableFileKind::Picture,
          "a picture");
    Check(ClassifyPrintableFile("clip.mp4") == PrintableFileKind::NotPrintable &&
          ClassifyPrintableFile("song.mp3") == PrintableFileKind::NotPrintable &&
          ClassifyPrintableFile("README") == PrintableFileKind::NotPrintable,
          "a video, a sound and a file with no extension are not");
    Check(ClassifyPrintableFile("notes.txt") == PrintableFileKind::NotPrintable,
          "plain text is left to the text printer");
}

void TestLoadPicture() {
    std::cout << "A picture file read for printing\n";
    const std::filesystem::path image =
            std::filesystem::path(__FILE__).parent_path().parent_path() / "media" / "images" / "artist.jpg";
    PrintablePicture picture;
    std::string error;
    if (!std::filesystem::exists(image)) {
        std::cout << "  [SKIP] " << image.string() << " is not here\n";
    } else {
        Check(LoadPrintablePicture(image.string(), picture, error) && picture.IsValid(),
              "a JPEG reads (" + error + ")");
        PrintablePicture shrunk;
        Check(LoadPrintablePicture(image.string(), shrunk, error, 64) &&
              std::max(shrunk.width, shrunk.height) == 64,
              "... and shrinks to the limit on its long side");
        Check(std::abs(static_cast<double>(shrunk.width) / shrunk.height -
                       static_cast<double>(picture.width) / picture.height) < 0.05,
              "... keeping its proportions");
    }
    PrintablePicture none;
    std::string noneError;
    Check(!LoadPrintablePicture("/no/such/picture.png", none, noneError) && !noneError.empty(),
          "a file that is not there is refused, and why");
}

void TestProtectedPdf() {
    std::cout << "A password-protected PDF, printed from its file\n";
    const std::string locked = std::string(MEDIAPRINT_FIXTURE_DIR) + "/pdf-aes256-locked.pdf";
    // Neither call gets as far as the print dialog: no display is needed.
    const IODeviceResult none = PrintFileWithDialog(locked, nullptr);
    const IODeviceResult wrong = PrintFileWithDialog(locked, nullptr, "daffodil");
#ifdef ULTRACANVAS_PLUGIN_PDF
    Check(PrintNeedsPassword(none), "without its password it is refused, asking for one (" + none.message + ")");
    Check(PrintNeedsPassword(wrong) && wrong.message != none.message,
          "with the wrong one too, saying it is not right (" + wrong.message + ")");

    // With its password: what PrintFileWithDialog draws once the print
    // dialog has answered - the unlocked page, in a PDF that needs none.
    std::vector<uint8_t> bytes;
    {
        FileBytesResult read = UltraCanvasFileLoader::LoadFile(locked);
        bytes = read.bytes;
    }
    auto document = PDFEngineFactory::Create();
    Check(document && document->OpenFromBytes(bytes, "tulip"), "its password opens it");
    if (!document || !document->IsOpen()) return;
    std::vector<uint8_t> drawn;
    std::string error;
    Check(MakeDrawnPagesPdf(*document, drawn, error, 72), "its pages are drawn into a new PDF (" + error + ")");
    auto reopened = PDFEngineFactory::Create();
    Check(reopened && reopened->OpenFromBytes(drawn), "... which opens without a password");
    if (reopened && reopened->IsOpen()) {
        const PDFPageInfo info = reopened->GetPageInfo(1);
        Check(Near(info.widthPt, 200, 1) && Near(info.heightPt, 200, 1), "... its page the size it was");
    }
#else
    Check(!none.success && !wrong.success, "without a PDF engine it is refused");
#endif
    Check(!PrintNeedsPassword(IODeviceResult::Error(IODeviceResultCode::Cancelled, "Printing was cancelled")) &&
          !PrintNeedsPassword(IODeviceResult::Error(IODeviceResultCode::AccessDenied, "The printer said no")),
          "a cancelled print, or a printer that refuses, is no call for a password");
    const IODeviceResult video = PrintFileWithDialog("clip.mp4", nullptr);
    Check(!video.success && video.code == IODeviceResultCode::NotSupported && !PrintNeedsPassword(video),
          "a video is refused as not printable");
}

} // namespace

int main() {
    UCImageRaster::InitializeImageSubsysterm("MediaPrintTest");
    TestLayout();
    const std::vector<uint8_t> pdf = TestPdf();
    TestPicturePages();
    TestPdfPages(pdf);
    TestDrawnPagesPdf(pdf);
    TestClassify();
    TestLoadPicture();
    TestProtectedPdf();
    std::cout << (g_failures == 0 ? "All media print checks passed\n" : "Media print checks FAILED\n");
    return g_failures == 0 ? 0 : 1;
}

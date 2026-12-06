// core/UltraCanvasMediaPrint.cpp
// A picture or a drawing on one page, and a PDF's pages, for printing.
// Version: 1.2.0 - a protected PDF prints from a file with its password (the unlocked pages
//                  drawn, after the print dialog); PrintFileAskingForPassword, PrintNeedsPassword
// Version: 1.1.0 - a file printed by its type; MakeDrawnPagesPdf; PrintPictureWithDialog
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasMediaPrint.h"

#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"
#include "Plugins/Documents/UltraCanvasPDF.h"   // IPDFDocument (the engine only with ULTRACANVAS_PLUGIN_PDF)
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"   // WordDocumentFormatFromExtension
#include "UltraCanvasApplication.h"   // PostToUIThread: print once the password dialog has closed
#include "UltraCanvasConfig.h"        // GetResourcesDir, for the Unlock dialog's lock
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasModalDialog.h"   // the password dialog
#include "UltraCanvasUtils.h"         // NormalizePath
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasPresentationOdp.h"
#include "UltraCanvasPresentationPpt.h"
#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasPresentationPrint.h"
#include "UltraCanvasRichTextEdit.h"
#include "UltraCanvasRichTextPrint.h"
#include "UltraCanvasSupportedFormats.h"

#include "DataFormats/UltraCanvasVectorRenderer.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPdfSurface.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasVectorPreview.h"   // RenderVectorDocumentPixmap

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace UltraCanvas {

namespace {

// What CreatePdfPrintPages says of a PDF that needs its password to open.
constexpr const char* kPdfNeedsPassword = "The PDF is password-protected";
constexpr double kPointsPerHundredthMM = 72.0 / 2540.0;
// Where the page setup gives no margins: enough for any printer's
// unprintable edge, little enough that the picture still fills the sheet.
constexpr double kDefaultMarginPt = 10.0 * 72.0 / 25.4;
// A page drawn for a device is sharp on paper at 300 dpi; more is memory, not
// detail (an A4 page at 600 dpi is 140 MB of pixels).
constexpr int kMaxRasterDpi = 300;

// What `picture` measures: its pixels, or the drawing's own size (else what
// it holds). False when it measures to nothing.
bool PictureSize(const PrintablePicture& picture, double& w, double& h) {
    if (picture.drawing) {
        w = picture.drawing->Size.width;
        h = picture.drawing->Size.height;
        if (w <= 0.0 || h <= 0.0) {
            const Rect2Dd bounds = picture.drawing->GetBoundingBox();
            w = bounds.width;
            h = bounds.height;
        }
    } else {
        w = picture.width;
        h = picture.height;
    }
    return w > 0.0 && h > 0.0;
}

// The largest w x h box with the aspect `aw` : `ah` inside `bw` x `bh`.
void FitBox(double aw, double ah, double bw, double bh, double& w, double& h) {
    const double scale = std::min(bw / aw, bh / ah);
    w = aw * scale;
    h = ah * scale;
}

// A quarter turn clockwise of tightly packed RGBA.
std::vector<uint8_t> RotateQuarter(const std::vector<uint8_t>& rgba, int width, int height) {
    std::vector<uint8_t> out(rgba.size());
    const int outWidth = height;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t from = (static_cast<size_t>(y) * width + x) * 4;
            const size_t to = (static_cast<size_t>(x) * outWidth + (outWidth - 1 - y)) * 4;
            std::copy_n(rgba.begin() + from, 4, out.begin() + to);
        }
    }
    return out;
}

// Whether a `w` x `h` picture fills more of `area` turned a quarter.
bool FitsLargerTurned(double w, double h, const IOPrintRect& area) {
    if (w <= 0.0 || h <= 0.0 || area.IsEmpty()) return false;
    double aw = 0.0, ah = 0.0, bw = 0.0, bh = 0.0;
    FitBox(w, h, area.width, area.height, aw, ah);
    FitBox(h, w, area.width, area.height, bw, bh);
    return bw * bh > aw * ah * 1.01;
}

// The scale from device dots to the pixels drawn off screen for them.
double RasterScale(const IOPrintPageMetrics& metrics) {
    const int dpi = std::max(metrics.dpiX, metrics.dpiY);
    return dpi > kMaxRasterDpi ? static_cast<double>(kMaxRasterDpi) / dpi : 1.0;
}

// A pixmap (premultiplied ARGB32) as RGBA on white.
std::vector<uint8_t> PixmapToRgba(UCPixmap& pixmap) {
    const int w = pixmap.GetRawWidth();
    const int h = pixmap.GetRawHeight();
    std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4);
    pixmap.Flush();
    const uint32_t* src = pixmap.GetPixelData();
    if (!src) return {};
    for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
        const uint32_t p = src[i];
        const uint32_t a = p >> 24;
        // Premultiplied over white: colour + (255 - alpha).
        out[i * 4 + 0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 16) & 0xFF) + (255 - a)));
        out[i * 4 + 1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 8) & 0xFF) + (255 - a)));
        out[i * 4 + 2] = static_cast<uint8_t>(std::min<uint32_t>(255, (p & 0xFF) + (255 - a)));
        out[i * 4 + 3] = 255;
    }
    return out;
}

// Page `pageNumber` (1-based) of `document` drawn at `dpi` as packed RGBA on
// white: a page's unpainted paper comes back transparent.
bool RenderPageOnWhite(IPDFDocument& document, int pageNumber, float dpi,
                       std::vector<uint8_t>& pixels, int& width, int& height) {
    PDFRenderSettings settings;
    settings.dpi = dpi;
    settings.colorMode = PDFColorMode::RGBA;
    const PDFRenderedPage rendered = document.RenderPage(pageNumber, settings);
    if (!rendered.IsValid() || rendered.stride < rendered.width * 4) return false;
    width = rendered.width;
    height = rendered.height;
    pixels.assign(static_cast<size_t>(width) * height * 4, 0);
    for (int y = 0; y < height; ++y) {
        const uint8_t* src = rendered.pixels.data() + static_cast<size_t>(y) * rendered.stride;
        uint8_t* dst = pixels.data() + static_cast<size_t>(y) * width * 4;
        for (int x = 0; x < width; ++x, src += 4, dst += 4) {
            const unsigned a = src[3];
            for (int c = 0; c < 3; ++c) dst[c] = static_cast<uint8_t>((src[c] * a + 255 * (255 - a) + 127) / 255);
            dst[3] = 255;
        }
    }
    return true;
}

// Draws the drawing fitted into `box` of `ctx`, keeping its aspect ratio.
void DrawDrawing(IRenderContext* ctx, const VectorStorage::VectorDocument& drawing,
                 double dw, double dh, const Rect2Dd& box) {
    const double fit = std::min(box.width / dw, box.height / dh);
    ctx->PushState();
    ctx->Translate(box.x + (box.width - dw * fit) * 0.5, box.y + (box.height - dh * fit) * 0.5);
    ctx->Scale(fit, fit);
    VectorRenderer renderer;
    VectorRenderOptions options;
    options.ViewportBounds = Rect2Dd(0, 0, dw, dh);
    renderer.SetOptions(options);
    renderer.RenderDocument(ctx, drawing);
    ctx->PopState();
}

// ===== THE PICTURE AS A PAGE TO DRAW =====
class PicturePrintPages : public IPrintPageSource {
public:
    explicit PicturePrintPages(PrintablePicture p) : picture(std::move(p)) {}

    IODeviceResult Prepare(IPrintPageTarget& target) override {
        const IOPrintPageMetrics metrics = target.GetMetrics();
        if (!metrics.IsValid()) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidArgument,
                                         "The printer reported no printable area");
        }
        double w = 0.0, h = 0.0;
        if (!PictureSize(picture, w, h)) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidArgument, "There is no picture to print");
        }
        const IOPrintRect area = metrics.PrintableArea();
        const bool turn = FitsLargerTurned(w, h, area);

        std::vector<uint8_t> pixels;
        int pw = 0, ph = 0;
        if (picture.drawing) {
            // Drawn at the size it lands on the page, as the device sees it
            // (capped), before it is turned.
            double bw = 0.0, bh = 0.0;
            const double scale = RasterScale(metrics);
            FitBox(w, h, (turn ? area.height : area.width) * scale,
                   (turn ? area.width : area.height) * scale, bw, bh);
            pw = std::max(1, static_cast<int>(std::lround(bw)));
            ph = std::max(1, static_cast<int>(std::lround(bh)));
            auto pixmap = RenderVectorDocumentPixmap(*picture.drawing, pw, ph, 1.0f, Colors::White);
            if (!pixmap) {
                return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                             "The drawing could not be drawn for the printer");
            }
            pw = pixmap->GetRawWidth();
            ph = pixmap->GetRawHeight();
            pixels = PixmapToRgba(*pixmap);
        } else {
            pixels = picture.rgba;
            pw = picture.width;
            ph = picture.height;
        }
        if (pixels.size() < static_cast<size_t>(pw) * ph * 4) {
            return IODeviceResult::Error(IODeviceResultCode::MediaError, "The picture has no pixels to print");
        }
        if (turn) {
            pixels = RotateQuarter(pixels, pw, ph);
            std::swap(pw, ph);
        }
        page = std::make_unique<ImagePageSource>(pixels.data(), pw, ph);
        return page->Prepare(target);
    }

    int GetPageCount() const override { return page ? page->GetPageCount() : 0; }

    IODeviceResult DrawPage(int pageIndex, IPrintPageTarget& target) override {
        if (!page) return IODeviceResult::Error(IODeviceResultCode::InvalidState, "The page was not prepared");
        return page->DrawPage(pageIndex, target);
    }

private:
    PrintablePicture picture;
    std::unique_ptr<ImagePageSource> page;
};

#ifdef ULTRACANVAS_PLUGIN_PDF
// ===== A PDF AS PAGES TO DRAW =====
class PdfPrintPages : public IPrintPageSource {
public:
    explicit PdfPrintPages(std::unique_ptr<IPDFDocument> d) : document(std::move(d)) {}

    IODeviceResult Prepare(IPrintPageTarget& target) override {
        metrics = target.GetMetrics();
        if (!metrics.IsValid()) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidArgument,
                                         "The printer reported no printable area");
        }
        pageCount = document ? document->GetPageCount() : 0;
        if (pageCount <= 0) {
            return IODeviceResult::Error(IODeviceResultCode::MediaError, "The document has no pages to print");
        }
        return IODeviceResult::Ok();
    }

    int GetPageCount() const override { return pageCount; }

    IODeviceResult DrawPage(int pageIndex, IPrintPageTarget& target) override {
        if (!document || pageIndex < 0 || pageIndex >= pageCount) {
            return IODeviceResult::Error(IODeviceResultCode::InvalidArgument, "No such page");
        }
        const PDFPageInfo info = document->GetPageInfo(pageIndex + 1);
        double w = info.widthPt, h = info.heightPt;
        if (info.rotationDegrees % 180 != 0) std::swap(w, h);
        if (w <= 0.0 || h <= 0.0) { w = 595.0; h = 842.0; }

        const IOPrintRect area = metrics.PrintableArea();
        const bool turn = FitsLargerTurned(w, h, area);
        // The resolution that makes the page, upright, as many pixels as it
        // covers on the device (capped).
        double bw = 0.0, bh = 0.0;
        FitBox(w, h, turn ? area.height : area.width, turn ? area.width : area.height, bw, bh);
        std::vector<uint8_t> pixels;
        int pw = 0, ph = 0;
        if (!RenderPageOnWhite(*document, pageIndex + 1, static_cast<float>(72.0 * bw * RasterScale(metrics) / w),
                               pixels, pw, ph)) {
            return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                         "Page " + std::to_string(pageIndex + 1) + " could not be drawn");
        }
        if (turn) pixels = RotateQuarter(pixels, pw, ph);
        ImagePageSource page(pixels.data(), turn ? ph : pw, turn ? pw : ph);
        const IODeviceResult prepared = page.Prepare(target);
        return prepared.success ? page.DrawPage(0, target) : prepared;
    }

private:
    std::unique_ptr<IPDFDocument> document;
    IOPrintPageMetrics metrics;
    int pageCount = 0;
};
#endif

} // namespace

bool PrintablePicture::IsValid() const {
    if (drawing) return true;
    return width > 0 && height > 0 && rgba.size() >= static_cast<size_t>(width) * height * 4;
}

PicturePrintLayout LayoutPictureOnPage(double pictureWidth, double pictureHeight, const IOPageSetup& page) {
    PicturePrintLayout layout;
    // The paper upright: which way round it lies is the picture's to say.
    IOPageSetup upright = page;
    upright.orientation = IOPrintOrientation::Portrait;
    IOPaperDimensions paper = upright.GetDimensions();
    if (!paper.IsValid()) paper = IOPaperSizeDimensions(IOPaperSize::A4);
    double pw = paper.widthHundredthsMM * kPointsPerHundredthMM;
    double ph = paper.heightHundredthsMM * kPointsPerHundredthMM;
    if ((pictureWidth > pictureHeight) != (pw > ph)) std::swap(pw, ph);
    layout.pageWidthPt = pw;
    layout.pageHeightPt = ph;

    double left = kDefaultMarginPt, top = kDefaultMarginPt, right = kDefaultMarginPt, bottom = kDefaultMarginPt;
    const IOPageMargins& m = page.margins;
    if (page.borderless) {
        left = top = right = bottom = 0.0;
    } else if (m.leftHundredthsMM > 0 || m.topHundredthsMM > 0 || m.rightHundredthsMM > 0 || m.bottomHundredthsMM > 0) {
        left = m.leftHundredthsMM * kPointsPerHundredthMM;
        top = m.topHundredthsMM * kPointsPerHundredthMM;
        right = m.rightHundredthsMM * kPointsPerHundredthMM;
        bottom = m.bottomHundredthsMM * kPointsPerHundredthMM;
        // The margins belong to the paper as the setup holds it; turned with it.
        if ((pw > ph) != (paper.widthHundredthsMM > paper.heightHundredthsMM)) {
            const double l = left, t = top, r = right, b = bottom;
            left = b; top = l; right = t; bottom = r;
        }
    }
    const double boxW = std::max(1.0, pw - left - right);
    const double boxH = std::max(1.0, ph - top - bottom);
    if (pictureWidth <= 0.0 || pictureHeight <= 0.0) return layout;
    FitBox(pictureWidth, pictureHeight, boxW, boxH, layout.width, layout.height);
    layout.x = left + (boxW - layout.width) * 0.5;
    layout.y = top + (boxH - layout.height) * 0.5;
    return layout;
}

bool MakePicturePrintPdf(const PrintablePicture& picture, const IOPageSetup& page,
                         std::vector<uint8_t>& pdf, std::string& error) {
    double w = 0.0, h = 0.0;
    if (!picture.IsValid() || !PictureSize(picture, w, h)) {
        error = "There is no picture to print";
        return false;
    }
    const PicturePrintLayout layout = LayoutPictureOnPage(w, h, page);

    auto surface = UltraCanvasPdfSurface::CreateInMemory(layout.pageWidthPt, layout.pageHeightPt, error);
    if (!surface) return false;
    IRenderContext* ctx = surface->GetContext();
    if (!ctx) {
        error = "The PDF has no page to draw on";
        return false;
    }
    const Rect2Dd box(layout.x, layout.y, layout.width, layout.height);
    if (picture.drawing) {
        DrawDrawing(ctx, *picture.drawing, w, h, box);
    } else {
        // The picture at its own resolution, scaled onto the page: drawing it
        // at the box's size in points would print it at 72 dpi.
        auto image = UCImageRaster::FromRgba(picture.rgba.data(), picture.width, picture.height);
        auto pixmap = image ? image->GetPixmap(0, 0, ImageFitMode::NoScale, 1.0f) : nullptr;
        if (!pixmap) {
            error = "The picture could not be prepared for the PDF";
            return false;
        }
        ctx->DrawPixmap(*pixmap, box, ImageFitMode::Fill);
    }
    if (!surface->Finish(error)) return false;
    pdf = surface->GetBytes();
    if (pdf.empty()) {
        error = "The PDF came out empty";
        return false;
    }
    return true;
}

void PrepareOptionsForPicture(IOPrintOptions& options) {
    options.page.orientation = IOPrintOrientation::Portrait;
}

IPrintPageSourcePtr CreatePicturePrintPages(const PrintablePicture& picture) {
    if (!picture.IsValid()) return nullptr;
    return std::make_shared<PicturePrintPages>(picture);
}

IPrintPageSourcePtr CreatePdfPrintPages(const std::vector<uint8_t>& pdf, std::string& error) {
#ifdef ULTRACANVAS_PLUGIN_PDF
    auto document = PDFEngineFactory::Create();
    if (!document) {
        error = "No PDF engine is available";
        return nullptr;
    }
    if (pdf.empty() || !document->OpenFromBytes(pdf)) {
        error = document->GetLastOpenError() == PDFOpenError::NeedsPassword
                ? kPdfNeedsPassword
                : "The PDF would not open";
        return nullptr;
    }
    return std::make_shared<PdfPrintPages>(std::move(document));
#else
    (void)pdf;
    error = "This build has no PDF engine";
    return nullptr;
#endif
}

bool MakeDrawnPagesPdf(IPDFDocument& document, std::vector<uint8_t>& pdf, std::string& error, int dpi) {
    const int count = document.GetPageCount();
    if (count <= 0) {
        error = "The document has no pages to print";
        return false;
    }
    dpi = std::clamp(dpi, 72, 600);
    std::unique_ptr<UltraCanvasPdfSurface> surface;
    for (int page = 1; page <= count; ++page) {
        std::vector<uint8_t> pixels;
        int pw = 0, ph = 0;
        if (!RenderPageOnWhite(document, page, static_cast<float>(dpi), pixels, pw, ph)) {
            error = "Page " + std::to_string(page) + " could not be drawn";
            return false;
        }
        // The page's own size, turned as it shows: what was drawn, in points.
        const double w = pw * 72.0 / dpi;
        const double h = ph * 72.0 / dpi;
        if (!surface) {
            surface = UltraCanvasPdfSurface::CreateInMemory(w, h, error);
            if (!surface) return false;
        } else {
            surface->NextPage(w, h);
        }
        IRenderContext* ctx = surface->GetContext();
        auto image = UCImageRaster::FromRgba(pixels.data(), pw, ph);
        auto pixmap = image ? image->GetPixmap(0, 0, ImageFitMode::NoScale, 1.0f) : nullptr;
        if (!ctx || !pixmap) {
            error = "Page " + std::to_string(page) + " could not be put in the PDF";
            return false;
        }
        ctx->DrawPixmap(*pixmap, Rect2Dd(0, 0, w, h), ImageFitMode::Fill);
    }
    if (!surface->Finish(error)) return false;
    pdf = surface->GetBytes();
    if (pdf.empty()) {
        error = "The PDF came out empty";
        return false;
    }
    return true;
}

IODeviceResult PrintPictureWithDialog(const PrintablePicture& picture, const std::string& documentName,
                                      UltraCanvasWindowBase* parent) {
    if (!picture.IsValid()) {
        return IODeviceResult::Error(IODeviceResultCode::InvalidArgument, "There is no picture to print");
    }
    // The PDF is made at the paper chosen, so the dialog comes first.
    NativePrintResult chosen = UltraCanvasNativeDialogs::RequestPrintSettings(documentName, parent);
    if (!chosen.IsOK()) {
        return IODeviceResult::Error(IODeviceResultCode::Cancelled, "The print dialog was cancelled");
    }
    std::vector<uint8_t> pdf;
    std::string error;
    if (!MakePicturePrintPdf(picture, chosen.options.page, pdf, error)) {
        return IODeviceResult::Error(IODeviceResultCode::MediaError, error);
    }
    PrepareOptionsForPicture(chosen.options);
    return PrintDocumentWithSettings(chosen, documentName, pdf, "application/pdf",
                                     CreatePicturePrintPages(picture));
}

bool LoadPrintablePicture(const std::string& path, PrintablePicture& picture, std::string& error, int maxEdge) {
    auto image = UCImageRaster::Get(path);
    if (!image || !image->IsValid() || image->GetWidth() <= 0 || image->GetHeight() <= 0) {
        error = "The picture could not be read";
        return false;
    }
    int w = image->GetWidth();
    int h = image->GetHeight();
    const int longEdge = std::max(w, h);
    std::shared_ptr<UCPixmap> pixmap;
    if (maxEdge > 0 && longEdge > maxEdge) {
        w = std::max(1, static_cast<int>(std::lround(static_cast<double>(w) * maxEdge / longEdge)));
        h = std::max(1, static_cast<int>(std::lround(static_cast<double>(h) * maxEdge / longEdge)));
        pixmap = image->GetPixmap(w, h, ImageFitMode::Fill, 1.0f);
    } else {
        pixmap = image->GetPixmap(0, 0, ImageFitMode::NoScale, 1.0f);
    }
    if (!pixmap || !pixmap->IsValid()) {
        error = "The picture could not be decoded";
        return false;
    }
    picture.rgba = PixmapToRgba(*pixmap);
    picture.width = pixmap->GetRawWidth();
    picture.height = pixmap->GetRawHeight();
    picture.drawing.reset();
    if (!picture.IsValid()) {
        error = "The picture could not be decoded";
        return false;
    }
    return true;
}

PrintableFileKind ClassifyPrintableFile(const std::string& path) {
    std::string ext = PathToUtf8(PathFromUtf8(path).extension());
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext.empty()) return PrintableFileKind::NotPrintable;
    if (ext == "pdf") return PrintableFileKind::Pdf;
    if (IsPptxExtension(ext) || IsOdpExtension(ext) || IsPptExtension(ext)) return PrintableFileKind::Presentation;
    switch (WordDocumentFormatFromExtension(ext)) {
        case WordDocumentFormat::Odt:
        case WordDocumentFormat::Docx:
        case WordDocumentFormat::LegacyDoc:
            return PrintableFileKind::WordDocument;
        default:
            break;
    }
    // A drawing prints as vectors; SVG among them, though the image
    // pipeline reads it too.
    if (UltraCanvasFileLoader::CanLoadVectorDocument(ext)) return PrintableFileKind::Drawing;
    for (const std::string& bitmap : UltraCanvasFileLoader::GetSupportedLoadExtensions(MediaFormatCategory::Bitmap)) {
        if (bitmap == ext) return PrintableFileKind::Picture;
    }
    return PrintableFileKind::NotPrintable;
}

namespace {
IODeviceResult Refused(const std::string& why) {
    return IODeviceResult::Error(IODeviceResultCode::MediaError, why);
}
}

namespace {
// What a protected PDF is refused with, without its password and with the wrong one.
const char* const kNeedsPassword = "It is password-protected";
const char* const kWrongPassword = "That password is not right";

IODeviceResult PasswordRefusal(const char* why) {
    return IODeviceResult::Error(IODeviceResultCode::AccessDenied, why);
}
}

bool PrintNeedsPassword(const IODeviceResult& result) {
    return !result.success && result.code == IODeviceResultCode::AccessDenied &&
           (result.message == kNeedsPassword || result.message == kWrongPassword);
}

IODeviceResult PrintFileWithDialog(const std::string& path, UltraCanvasWindowBase* parent,
                                   const std::string& password) {
    const std::string name = PathToUtf8(PathFromUtf8(path).filename());
    std::string error;
    switch (ClassifyPrintableFile(path)) {
        case PrintableFileKind::Pdf: {
            FileBytesResult read = UltraCanvasFileLoader::LoadFile(path);
            if (!read.success || read.bytes.empty()) return Refused(read.error.empty() ? "It could not be read" : read.error);
            // Pages for the printers that cannot read a PDF; without a PDF
            // engine there are none, and those printers say so by name.
            IPrintPageSourcePtr pages = CreatePdfPrintPages(read.bytes, error);
            if (!pages && error == kPdfNeedsPassword) {
#ifdef ULTRACANVAS_PLUGIN_PDF
                if (password.empty()) return PasswordRefusal(kNeedsPassword);
                auto document = PDFEngineFactory::Create();
                if (!document) return Refused("No PDF engine is available");
                if (!document->OpenFromBytes(read.bytes, password)) {
                    const PDFOpenError why = document->GetLastOpenError();
                    if (why == PDFOpenError::WrongPassword || why == PDFOpenError::NeedsPassword) {
                        return PasswordRefusal(kWrongPassword);
                    }
                    return Refused("It would not open");
                }
                // Asked first: the pages are drawn only for a print that goes ahead.
                NativePrintResult chosen = UltraCanvasNativeDialogs::RequestPrintSettings(name, parent);
                if (!chosen.IsOK()) {
                    return IODeviceResult::Error(IODeviceResultCode::Cancelled, "Printing was cancelled");
                }
                std::vector<uint8_t> drawn;
                if (!MakeDrawnPagesPdf(*document, drawn, error)) return Refused(error);
                document->Close();
                return PrintDocumentWithSettings(chosen, name, drawn, "application/pdf",
                                                 CreatePdfPrintPages(drawn, error));
#else
                return Refused("It is password-protected, and this build has no PDF engine to open it");
#endif
            }
            return PrintDocumentWithDialog(name, read.bytes, "application/pdf", parent, pages);
        }
        case PrintableFileKind::WordDocument: {
            auto document = UltraCanvasFileLoader::LoadTextDocument(path, error);
            if (!document) return Refused(error.empty() ? "It could not be read" : error);
            // Laid out as print lays it out, by an element of its own that is
            // never shown.
            auto layout = std::make_shared<UltraCanvasRichTextEdit>("PrintFileLayout", 0, 0, 1, 1);
            layout->SetShowFontNotice(false);
            layout->SetDocument(document);
            std::vector<uint8_t> pdf;
            if (!layout->ExportToPdf(pdf, error)) return Refused(error);
            return PrintDocumentWithDialog(name, pdf, "application/pdf", parent, CreateRichDocumentPrintPages(*layout));
        }
        case PrintableFileKind::Presentation: {
            PptxPresentation deck;
            if (!UltraCanvasFileLoader::LoadPresentation(path, deck, error, std::string(), true)) {
                return Refused(error.empty() ? "It could not be read" : error);
            }
            auto pages = std::make_shared<PresentationPrintPages>(deck);
            std::vector<uint8_t> pdf;
            if (!pages->ExportPdf(pdf, error)) return Refused(error);
            return PrintDocumentWithDialog(name, pdf, "application/pdf", parent, pages);
        }
        case PrintableFileKind::Drawing: {
            PrintablePicture picture;
            picture.drawing = UltraCanvasFileLoader::LoadVectorDocument(path, error);
            if (!picture.drawing) {
                // A drawing no reader takes may still be a picture the image
                // pipeline draws (an SVG without the vector plugin).
                if (!LoadPrintablePicture(path, picture, error)) return Refused(error);
            }
            return PrintPictureWithDialog(picture, name, parent);
        }
        case PrintableFileKind::Picture: {
            PrintablePicture picture;
            if (!LoadPrintablePicture(path, picture, error)) return Refused(error);
            return PrintPictureWithDialog(picture, name, parent);
        }
        case PrintableFileKind::NotPrintable:
            break;
    }
    return IODeviceResult::Error(IODeviceResultCode::NotSupported, "Files of this type do not print");
}

namespace {
// The Unlock dialog, then the print: again, saying so, while the password is
// not right.
void AskPasswordThenPrint(const std::string& path, UltraCanvasWindowBase* parent,
                          std::function<void(const IODeviceResult&)> done, const std::string& note) {
    const std::string name = PathToUtf8(PathFromUtf8(path).filename());
    InputDialogConfig ask;
    ask.title = Tr("Print");
    ask.inputLabel = (note.empty() ? std::string() : note + "\n") + TrF("Password for {0}:", name);
    ask.inputType = InputType::Password;
    ask.iconAboveInput = NormalizePath(GetResourcesDir() + "media/icons/unlock.svg");
    UltraCanvasDialogManager::ShowInputDialog(ask,
        [path, parent, done](DialogResult answer, const std::string& typed) {
            if (answer != DialogResult::OK) {
                if (done) done(IODeviceResult::Error(IODeviceResultCode::Cancelled, "Printing was cancelled"));
                return;
            }
            // Printed on the next turn of the loop, once this dialog has
            // closed, so the print dialog does not open on top of it.
            auto print = [path, parent, done, password = typed]() mutable {
                IODeviceResult result = PrintFileWithDialog(path, parent, password);
                std::fill(password.begin(), password.end(), '\0');
                if (PrintNeedsPassword(result)) {
                    AskPasswordThenPrint(path, parent, done, Tr("That password is not right."));
                    return;
                }
                if (done) done(result);
            };
            if (auto* app = UltraCanvasApplicationBase::GetCurrent()) {
                app->PostToUIThread(std::move(print));
            } else {
                print();
            }
        }, parent);
}
}

void PrintFileAskingForPassword(const std::string& path, UltraCanvasWindowBase* parent,
                                std::function<void(const IODeviceResult&)> done) {
    const IODeviceResult result = PrintFileWithDialog(path, parent);
    if (PrintNeedsPassword(result)) {
        AskPasswordThenPrint(path, parent, std::move(done), std::string());
        return;
    }
    if (done) done(result);
}

} // namespace UltraCanvas

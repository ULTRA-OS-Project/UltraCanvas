// core/UltraCanvasMediaPrint.cpp
// A picture or a drawing on one page, and a PDF's pages, for printing.
// Version: 1.0.0
// Author: UltraCanvas Framework

#include "UltraCanvasMediaPrint.h"

#include "DataFormats/UltraCanvasVectorRenderer.h"
#include "DataFormats/UltraCanvasVectorStorage.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasPdfSurface.h"
#include "UltraCanvasRenderContext.h"
#include "UltraCanvasVectorPreview.h"   // RenderVectorDocumentPixmap

#ifdef ULTRACANVAS_PLUGIN_PDF
#include "Plugins/Documents/UltraCanvasPDF.h"
#endif

#include <algorithm>
#include <cmath>
#include <utility>

namespace UltraCanvas {

namespace {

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
        PDFRenderSettings settings;
        settings.dpi = static_cast<float>(72.0 * bw * RasterScale(metrics) / w);
        settings.colorMode = PDFColorMode::RGBA;
        PDFRenderedPage rendered = document->RenderPage(pageIndex + 1, settings);
        if (!rendered.IsValid()) {
            return IODeviceResult::Error(IODeviceResultCode::MediaError,
                                         "Page " + std::to_string(pageIndex + 1) + " could not be drawn");
        }
        // Packed RGBA on white: a page's unpainted paper is transparent.
        const int pw = rendered.width, ph = rendered.height;
        std::vector<uint8_t> pixels(static_cast<size_t>(pw) * ph * 4);
        for (int y = 0; y < ph; ++y) {
            const uint8_t* src = rendered.pixels.data() + static_cast<size_t>(y) * rendered.stride;
            uint8_t* dst = pixels.data() + static_cast<size_t>(y) * pw * 4;
            for (int x = 0; x < pw; ++x, src += 4, dst += 4) {
                const unsigned a = src[3];
                for (int c = 0; c < 3; ++c) dst[c] = static_cast<uint8_t>((src[c] * a + 255 * (255 - a) + 127) / 255);
                dst[3] = 255;
            }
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
        error = "The PDF would not open";
        return nullptr;
    }
    return std::make_shared<PdfPrintPages>(std::move(document));
#else
    (void)pdf;
    error = "This build has no PDF engine";
    return nullptr;
#endif
}

} // namespace UltraCanvas

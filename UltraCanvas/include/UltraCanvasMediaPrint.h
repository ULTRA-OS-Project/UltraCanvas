// include/UltraCanvasMediaPrint.h
// Printing what a viewer shows: a picture or a drawing on one page, and a
// PDF's pages for the printers that cannot read a PDF.
//
// Why this exists. A print job carries a PDF, which CUPS and an IPP printer
// that reads PDF print as it is, and the same document as pages to draw
// (IPrintPageSource, UltraCanvasIODevicePrinterPage.h) for the printers that
// cannot - the Windows GDI renderer, GutenPrint, IPP without PDF
// (PrintDocumentWithDialog, UltraCanvasIODevicePrintDialog.h). A word
// processor has both (UltraCanvasRichTextPrint.h); a picture has neither, and
// a PDF has only the first. This makes the missing halves, so a viewer prints
// every one of them the same way.
//
// A picture is put on the page that fits it: the paper the print dialog
// chose, turned so that its long side lies along the picture's, and the
// picture as large as the margins allow, centred. Which way round the page
// is follows the picture, not the dialog's orientation - a landscape photo
// prints across a portrait sheet's long side by turning, never at half size.
// So the job is sent Portrait (PrepareOptionsForPicture), and the PDF's own
// page carries the turn.
//
// Usage - ask first, because the PDF is made at the paper chosen:
//
// doc-check: std::shared_ptr<UltraCanvasWindow> window;
// doc-check: std::vector<uint8_t> rgba; int width = 0, height = 0;
// doc-check: example
//     PrintablePicture picture;
//     picture.rgba = rgba;   // 8-bit RGBA, top-down, width * 4 per row
//     picture.width = width;
//     picture.height = height;
//     NativePrintResult chosen = UltraCanvasNativeDialogs::RequestPrintSettings("Photo.jpg", window.get());
//     std::vector<uint8_t> pdf;
//     std::string error;
//     if (chosen.IsOK() && MakePicturePrintPdf(picture, chosen.options.page, pdf, error)) {
//         PrepareOptionsForPicture(chosen.options);
//         PrintDocumentWithSettings(chosen, "Photo.jpg", pdf, "application/pdf",
//                                   CreatePicturePrintPages(picture));
//     }
//
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "IODeviceManager/UltraCanvasIODevicePrinterPage.h"
#include "IODeviceManager/UltraCanvasIODevicePrinterTypes.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace VectorStorage { class VectorDocument; }

// ===== A PICTURE OR A DRAWING =====
// One of the two: pixels, or a drawing. A drawing prints as vectors in the
// PDF - sharp at any size - and is drawn at the printer's resolution for the
// printers that draw.
struct PrintablePicture {
    // 8 bits per channel RGBA, not premultiplied, top-down, width * 4 bytes
    // per row - the picture as it is shown, its edits applied.
    std::vector<uint8_t> rgba;
    int width = 0;
    int height = 0;
    // A drawing (UltraCanvasFileLoader::LoadVectorDocument): its own size, or
    // what it holds, is what is fitted to the page.
    std::shared_ptr<const VectorStorage::VectorDocument> drawing;

    bool IsValid() const;
};

// The sheet a picture prints on, in points: `page`'s paper (A4 when it names
// none), turned to the picture's orientation. Exposed for tests and a print
// preview, with the rectangle the picture fills inside the margins.
struct PicturePrintLayout {
    double pageWidthPt = 0.0;
    double pageHeightPt = 0.0;
    double x = 0.0, y = 0.0, width = 0.0, height = 0.0;   // the picture, in points
};
// `pictureWidth` x `pictureHeight` are the picture's proportions: pixels, or
// a drawing's points.
PicturePrintLayout LayoutPictureOnPage(double pictureWidth, double pictureHeight, const IOPageSetup& page);

// The picture as a one-page PDF on the page that fits it. The margins are the
// page setup's, or 10 mm when it gives none (none when it is borderless).
// False, with `error`, when there is nothing to draw or the PDF cannot be made.
bool MakePicturePrintPdf(const PrintablePicture& picture, const IOPageSetup& page,
                         std::vector<uint8_t>& pdf, std::string& error);

// The dialog's options made to agree with the PDF above: Portrait, since its
// page already lies the way the picture does - a Landscape option on top of
// it would turn it a second time.
void PrepareOptionsForPicture(IOPrintOptions& options);

// The same picture as a page to draw, for the printers that cannot take the
// PDF: fitted to the printable area, turned a quarter when it fits larger
// that way. A drawing is drawn at the device's resolution, up to 300 dpi.
IPrintPageSourcePtr CreatePicturePrintPages(const PrintablePicture& picture);

// ===== A PDF'S PAGES =====
// A PDF as pages to draw, for the printers that cannot read it: each page
// drawn at the device's resolution (up to 300 dpi) on white, fitted to the
// printable area and turned a quarter when it fits larger that way. The bytes
// are copied, so the job does not depend on the caller's buffer or file.
// Null, with `error`, when the PDF does not open or this build has no PDF
// engine (ULTRACANVAS_PLUGIN_PDF).
IPrintPageSourcePtr CreatePdfPrintPages(const std::vector<uint8_t>& pdf, std::string& error);

} // namespace UltraCanvas

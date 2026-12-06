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
// Version: 1.2.0 - a password-protected PDF prints from a file too: PrintFileWithDialog takes its
//                  password and prints the unlocked pages drawn (MakeDrawnPagesPdf);
//                  PrintFileAskingForPassword asks for it; PrintNeedsPassword
// Version: 1.1.0 - PrintFileWithDialog / ClassifyPrintableFile: a file printed by its type
//                  (a picture, a drawing, a PDF, a word-processing document, a deck);
//                  PrintPictureWithDialog; LoadPrintablePicture; MakeDrawnPagesPdf, for a
//                  PDF a printer cannot read as it is (one opened with its password)
// Version: 1.0.0
// Author: UltraCanvas Framework
#pragma once

#include "IODeviceManager/UltraCanvasIODevicePrinterPage.h"
#include "IODeviceManager/UltraCanvasIODevicePrinterTypes.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

namespace VectorStorage { class VectorDocument; }
class IPDFDocument;            // Plugins/Documents/UltraCanvasPDF.h
class UltraCanvasWindowBase;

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

// A document's pages drawn - at `dpi`, on white - each onto a page of its own
// size in a new PDF. For a PDF a printer cannot be handed as it is: one opened
// with its password, whose bytes stay encrypted, prints from the pages the
// user unlocked. The new PDF carries no password. Any IPDFDocument will do -
// the one a PDF view holds open. False, with `error`, when a page does not draw.
bool MakeDrawnPagesPdf(IPDFDocument& document, std::vector<uint8_t>& pdf, std::string& error,
                       int dpi = 300);

// ===== PRINTING =====
// The print dialog, then the picture on the page that fits it: what the
// usage example above does, in one call. A cancelled dialog comes back as
// IODeviceResultCode::Cancelled.
IODeviceResult PrintPictureWithDialog(const PrintablePicture& picture, const std::string& documentName,
                                      UltraCanvasWindowBase* parent = nullptr);

// A picture file read for printing - pixels shrunk to `maxEdge` on the long
// side when larger (6000 holds A3 at 300 dpi). False, with `error`, when the
// image pipeline cannot read it.
bool LoadPrintablePicture(const std::string& path, PrintablePicture& picture, std::string& error,
                          int maxEdge = 6000);

// ===== A FILE, BY ITS TYPE =====
// What PrintFileWithDialog makes of a file, from its name: a PDF, a
// word-processing document (odt, docx, doc and their templates), a deck
// (pptx, odp, ppt and kin), a drawing FileLoader reads (svg, dxf, emf, ...),
// a picture the image pipeline reads - or nothing it prints. Plain text is
// not here: PrintTextWithDialog prints it.
enum class PrintableFileKind { NotPrintable, Picture, Drawing, Pdf, WordDocument, Presentation };
PrintableFileKind ClassifyPrintableFile(const std::string& path);

// Prints a file as the Media Viewer prints it shown: the print dialog, then
// a PDF and its pages to draw - the PDF as it is, a document's or a deck's
// pages as they lay out, a picture or a drawing on the page that fits it.
// Read through UltraCanvasFileLoader. A file of no printable kind is refused
// as NotSupported; a cancelled dialog comes back as Cancelled.
//
// A password-protected PDF opens with `password` and prints as its unlocked
// pages, drawn into a PDF without a password (MakeDrawnPagesPdf): its own
// bytes stay encrypted, and a printer has no password to read them with.
// Without its password, or with the wrong one, it is refused before the print
// dialog shows - PrintNeedsPassword(result) is true - so the caller can ask
// and call again; PrintFileAskingForPassword does that. `password` is not
// used for a file that opens without one. Other password-protected files (a
// deck, a document) are refused with a message saying so.
IODeviceResult PrintFileWithDialog(const std::string& path, UltraCanvasWindowBase* parent = nullptr,
                                   const std::string& password = std::string());

// Whether PrintFileWithDialog refused a file for want of its password (none
// was given, or not the right one).
bool PrintNeedsPassword(const IODeviceResult& result);

// PrintFileWithDialog, asking for a protected PDF's password in a dialog over
// `parent` first - again, saying so, while it is not right. Every other file
// goes straight to the print dialog. `done` gets the outcome: Cancelled when
// either dialog is cancelled. It may run after this returns (from the
// password dialog's answer), so whatever it captures must outlive the dialog.
// The password is used for this one print and then dropped.
void PrintFileAskingForPassword(const std::string& path, UltraCanvasWindowBase* parent,
                                std::function<void(const IODeviceResult&)> done);

} // namespace UltraCanvas

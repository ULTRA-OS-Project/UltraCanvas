// include/UltraCanvasOfficeClipboard.h
// Copy and paste between the office elements - the spreadsheet grid
// (UltraCanvasSpreadsheet), the document editor (UltraCanvasRichTextEdit) and
// the slide editor (UltraCanvasSlideEdit) - through the system clipboard's
// flavours, which other programs read and write as well:
//
//   cells             an HTML table and tab-separated text (the grid's Copy).
//                     A document reads the table as a table
//                     (UCRichDocument::FromHTML); a slide makes a table shape
//                     of it (PptxTableCellsFromHtml / FromText).
//   a document's      HTML and its text; a slide makes a text box of it
//   selection         (PptxParagraphsFromClipboardHtml), keeping bold, italic,
//                     underline, colour, size and lists.
//   slide shapes      their text and HTML (PptxShapesAsClipboardText / Html):
//                     a table as a table, the rest as paragraphs.
//   a chart           the one thing the flavours cannot carry: the office
//                     clipboard below keeps the chart's data (RichChart) in
//                     this process, beside a picture of it (HTML) and its data
//                     (tab-separated text) on the system clipboard for every
//                     other program. A document pastes it as a chart frame, a
//                     slide as a chart shape - a static copy; a live link to
//                     the cells is a later step.
//   a picture         an image on the clipboard with no text beside it (a
//                     screenshot, a picture copied in a browser or a drawing
//                     program), or picture files copied in a file manager:
//                     GetClipboardPictures. A document pastes each at the
//                     caret, a slide as a picture shape.
//
// A picture comes into an office document three ways - pasted, dropped on it
// as a file, chosen in a dialog - and all three read it here
// (LoadOfficePicture, MakeOfficePicture), so each takes every picture type
// this build decodes - as a file a drawing and a 3D model too - and stores it
// in a type the office file formats carry.
//
// Nothing here needs a window: the converters are plain functions, and the
// office clipboard reads the system clipboard only to know whether it is
// still the newest copy.
//
// doc-check: example
//   std::vector<std::vector<std::string>> rows;
//   if (ClipboardTableFromTabbedText("Item\tPrice\nTea\t2.50", rows)) {
//       PptxTableCells cells = PptxTableCellsFromRows(rows);   // a slide table's cells
//   }
//
// Version: 1.3.0 - OfficeSvgPngCopy: the PNG copy an Office file keeps beside an SVG picture
// Version: 1.2.0 - LoadOfficePicture reads drawings, layered images and 3D models too (UltraCanvasFileLoader::
//                  LoadPictureAs), and a camera's raw file, which was kept as the TIFF it starts like;
//                  LoadOfficePictureInBackground
// Version: 1.1.0 - pictures: OfficePicture, IsOfficePictureFile, LoadOfficePicture, MakeOfficePicture,
//                  GetClipboardPictures (a clipboard image, picture files copied in a file manager)
// Version: 1.0.0 - tables, text and shapes between the flavours; the office clipboard's chart
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasPresentationPptx.h"
#include "UltraCanvasRichDocument.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace UltraCanvas {

// Rows of cell texts, as a table is copied.
using ClipboardCellRows = std::vector<std::vector<std::string>>;
// Rows of cells, each cell's paragraphs: a slide table's text (PptxShape::rows).
using PptxTableCells = std::vector<std::vector<std::vector<PptxParagraph>>>;

// ===== TABLES =====
// The first <table> of an HTML fragment as rows of cell texts, through
// thead / tbody / tfoot; a cell spanning columns or rows leaves the cells it
// covers empty. False when there is no table with a cell.
bool ClipboardTableFromHtml(const std::string& html, ClipboardCellRows& rows);
// True when the fragment's text is all in its first table: cells, not a
// document's selection that holds a table among its paragraphs.
bool ClipboardHtmlIsTable(const std::string& html);
// Tab-separated text as spreadsheets copy cells: a tab between cells, a line
// per row, a value holding a tab, a line break or a quote in quotes. False
// for text without a tab, which is text, not cells.
bool ClipboardTableFromTabbedText(const std::string& text, ClipboardCellRows& rows);

// The cells as a slide table's: a paragraph per line of each cell's text.
PptxTableCells PptxTableCellsFromRows(const ClipboardCellRows& rows);
// The fragment's first table as a slide table's cells, each cell's look
// (bold, italic, underline, colour, alignment) kept. False when the fragment
// holds no table, or holds text outside it (ClipboardHtmlIsTable).
bool PptxTableCellsFromHtml(const std::string& html, PptxTableCells& cells);

// ===== TEXT =====
// A document's selection (HTML) as a text box's paragraphs: each paragraph,
// heading and list item one, its runs' look kept; `look` gives what the HTML
// does not say (the typeface, the size). A table's rows become lines, its
// cells separated by a tab; pictures are left out.
std::vector<PptxParagraph> PptxParagraphsFromClipboardHtml(const std::string& html, const PptxRun& look);
// Plain text as a text box's paragraphs: a paragraph per line, in `look`.
std::vector<PptxParagraph> PptxParagraphsFromClipboardText(const std::string& text, const PptxRun& look);

// Slide shapes for other programs: their text (a shape's paragraphs a line
// each, a table's rows a line each with a tab between cells, an empty line
// between shapes) and HTML (a table as a <table>, the rest as paragraphs
// with their look).
std::string PptxShapesAsClipboardText(const std::vector<PptxShape>& shapes);
std::string PptxShapesAsClipboardHtml(const std::vector<PptxShape>& shapes);

// ===== CHARTS: THE OFFICE CLIPBOARD =====
// The chart's data as tab-separated text, as a spreadsheet pastes it: its
// title on the first line when it has one, then a row of the series' names
// after an empty cell, then a row per category with its values.
std::string RichChartAsClipboardText(const RichChart& chart);
// The chart drawn as a `width` x `height` PNG on white, by the chart engine.
// False when it has nothing to draw.
bool RichChartToPng(const RichChart& chart, int width, int height, std::vector<uint8_t>& png);

// Keeps `chart` (drawn `widthPx` x `heightPx` where it was copied) in this
// process, and puts it on the system clipboard for other programs: a picture
// of it (HTML) and its data (RichChartAsClipboardText). False when the chart
// has nothing to show.
bool CopyChartToClipboard(const RichChart& chart, int widthPx, int heightPx);
// The chart CopyChartToClipboard kept, while the system clipboard still
// holds what it put there (or no system clipboard is to be had); false once
// anything else was copied since, or none was copied.
bool GetClipboardChart(RichChart& chart, int& widthPx, int& heightPx);
void ClearClipboardChart();

// ===== PICTURES =====
// A picture on its way into an office document, in a type its file formats
// carry.
struct OfficePicture {
    std::vector<uint8_t> bytes;
    std::string mimeType;   // "image/png", "image/jpeg", "image/svg+xml" ...
    std::string name;       // a file name ending in the type's extension: "photo.jpg", "picture.png"
    std::string title;      // its file's name without the extension ("photo"); empty when it came without a file
    int widthPx = 0;        // its size in pixels; 0 where the type states none
    int heightPx = 0;       // (a metafile)
};

// Which office file takes the picture. Both keep PNG, JPEG, GIF, BMP, TIFF,
// SVG, EMF and WMF as they are; a text document keeps WebP too, which
// OpenDocument carries and a presentation's writers do not. Every other type
// the image pipeline decodes - HEIC, AVIF, JPEG XL, TGA, ICO ... - is stored
// as PNG, at most kOfficePictureMaxSide pixels on its longer side.
enum class OfficePictureUse { Document, Slide };
constexpr int kOfficePictureMaxSide = 4096;
// The longer side a drawing or a 3D model is drawn at, which has no pixels of
// its own: sharp across a printed page and on a screen's whole width.
constexpr int kOfficePictureDrawnSide = 2048;

// True when `path` (UTF-8) names a picture by its extension: one of the
// types above, or any bitmap, layered image, drawing or 3D model this build
// reads (UltraCanvasFileLoader::GetPictureCategory) - a file to put on the
// page where it was dropped. Not a PDF, which is a document of its own and
// opens. Reads nothing.
bool IsOfficePictureFile(const std::string& path);
// `bytes` as an office picture. The bytes say which type they are; `hint` -
// a file name, a MIME type ("image/png") or a bare subtype ("png"), as the
// clipboard backends name an image - names the picture and settles what the
// bytes leave open. False when they are not a picture this build reads.
bool MakeOfficePicture(const std::vector<uint8_t>& bytes, const std::string& hint, OfficePictureUse use,
                       OfficePicture& picture);
// The picture file at `path` (UTF-8), read through UltraCanvasFileLoader (a
// compressed .svgz as its SVG): kept in its type as above, and any other file
// that can be looked at as a picture - a HEIC, a camera's raw file, a DXF or a
// CorelDRAW drawing, a PDF's first page, an STL model - stored as PNG, or as
// JPEG where nothing shows through and the PNG would be large (LoadPictureAs).
// What a drawing leaves open stays open, as in an SVG. False for a file that
// is missing, empty or not a picture this build reads. A large model takes
// seconds: a chooser reads it with LoadOfficePictureInBackground.
bool LoadOfficePicture(const std::string& path, OfficePictureUse use, OfficePicture& picture);
// The same on a worker thread, then `onRead` on the UI thread with whether it
// was read (UltraCanvasFileLoader::LoadInBackground). The window may be gone
// by then: `onRead` holds a weak_ptr and looks at it first.
void LoadOfficePictureInBackground(const std::string& path, OfficePictureUse use,
                                   std::function<void(bool read, OfficePicture& picture)> onRead);

// The pictures the system clipboard holds for a paste: the picture files
// among the files copied in a file manager (their names are on the clipboard
// as text as well, and are not what to paste), else its image when there is
// no text beside it - cells copied in a spreadsheet come with a picture of
// themselves, and there the cells are pasted. False when it holds neither.
bool GetClipboardPictures(OfficePictureUse use, std::vector<OfficePicture>& pictures);

// ===== AN SVG PICTURE IN AN OFFICE FILE =====
// The PNG copy the .docx, .xlsx and .pptx writers keep beside an SVG picture
// for the programs that draw no SVG (UltraCanvasDrawingML.h: how the blip
// names both).
//
// doc-check: example
//   std::vector<uint8_t> svg, png;   // svg: an SVG's bytes
//   bool drawn = OfficeSvgPngCopy(svg, 120.0, 80.0, png);   // shown 120 x 80 points
//
// The PNG copy of an SVG's bytes, drawn `widthPt` x `heightPt` points as it
// is shown at 192 pixels an inch (two pixels to the screen's one); without a
// size (0), its own size at the same density, no less than
// kOfficeSvgCopyMinSide pixels on its longer side. Never more than
// kOfficePictureMaxSide pixels on its longer side. False when the bytes are
// no SVG the image pipeline draws.
constexpr int kOfficeSvgCopyMinSide = 1024;
bool OfficeSvgPngCopy(const std::vector<uint8_t>& svg, double widthPt, double heightPt, std::vector<uint8_t>& png);

} // namespace UltraCanvas

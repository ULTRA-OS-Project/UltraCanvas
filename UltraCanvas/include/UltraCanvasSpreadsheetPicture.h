// include/UltraCanvasSpreadsheetPicture.h
// A picture on a spreadsheet: a picture file's bytes - PNG, JPEG, GIF, BMP,
// TIFF, SVG, a Windows metafile (EMF, WMF) - anchored to cells as a chart is
// (SpreadsheetChartAnchor: its corners a few pixels into two cells), so it
// moves and stretches with the cells under it. It has a name ("Picture 1")
// and a description, its alt text.
//
// A sheet keeps its pictures (SpreadsheetSheet::GetPictures), drawn above
// the cells and under the charts. The grid (UltraCanvasSpreadsheet) inserts
// one at the active cell (InsertPicture), selects one with a click, moves and
// resizes it with handles (a corner keeps its proportions), deletes it with
// Delete, and each change is an undo step; it is printed and written to a
// PDF where it stands. .xlsx keeps a picture in the sheet's drawing part
// (xl/drawings/drawingN.xml, beside its charts) as a twoCellAnchor holding
// an xdr:pic whose a:blip names the picture's bytes (xl/media/imageN.png);
// .ods as a draw:frame holding a draw:image (Pictures/...) in the sheet's
// table:shapes, or in the cell it is anchored to.
//
// doc-check: SpreadsheetSheet& sheet; std::shared_ptr<UltraCanvasSpreadsheet> grid; std::vector<uint8_t> png;
// doc-check: example
//     SpreadsheetPicture logo = MakeSpreadsheetPicture(png, "image/png");
//     logo.description = "The company's logo";
//     PlaceSpreadsheetPicture(sheet, logo, 1, 4);   // its own size, its corner in E2
//     grid->InsertPicture(logo);                    // on the active sheet, one undo step
//
// Version: 1.0.0 - SpreadsheetPicture, MakeSpreadsheetPicture, PlaceSpreadsheetPicture, DrawSpreadsheetPicture;
//                  in .xlsx (xdr:pic) and .ods (draw:image)
// Last Modified: 2026-12-28
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasSpreadsheetChart.h"   // SpreadsheetChartAnchor

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

class IRenderContext;
class SpreadsheetSheet;
class UltraCanvasSpreadsheet;

struct SpreadsheetPicture {
    std::string name;            // "Picture 1"
    std::string description;     // its alt text
    SpreadsheetChartAnchor anchor;
    std::string mimeType;        // "image/png", "image/jpeg", "image/svg+xml", "image/x-emf" ...
    // The picture file's bytes, shared by the copies an undo step keeps:
    // never changed once made (a new picture gets new bytes).
    std::shared_ptr<const std::vector<uint8_t>> data;

    bool HasData() const { return data && !data->empty(); }
};

// A picture of `bytes`, not placed yet. `mimeType` empty: the bytes say
// which type they are (PNG, JPEG, GIF, BMP, TIFF, WebP, SVG, EMF, WMF).
SpreadsheetPicture MakeSpreadsheetPicture(std::vector<uint8_t> bytes, const std::string& mimeType = std::string());

// The MIME type `bytes` are by their first bytes; "" for none known.
std::string SpreadsheetPictureMimeType(const std::vector<uint8_t>& bytes);
// The file extension a picture of `mimeType` is stored with: "png", "jpeg",
// "gif", "bmp", "tiff", "webp", "svg", "emf", "wmf"; "png" for others.
std::string SpreadsheetPictureExtension(const std::string& mimeType);

// The picture's own size in pixels (one to each 1/96 inch): its pixels, a
// drawing's (SVG, metafile) stated size. False when its bytes say none.
bool SpreadsheetPictureOwnSize(const SpreadsheetPicture& picture, int& width, int& height);

// Anchors `picture` with its top-left corner at cell (`row`, `col`) of
// `sheet`, at its own size - made smaller, its proportions kept, to fit in
// `maxWidth` x `maxHeight` pixels; 320 x 240 when its size is unknown.
void PlaceSpreadsheetPicture(const SpreadsheetSheet& sheet, SpreadsheetPicture& picture, int row, int col,
                             int maxWidth = 640, int maxHeight = 480);

// Draws `picture` stretched over `target` of `ctx` (the grid, a printed
// page): a bitmap as pixels, a metafile as its vectors. The decoded picture
// is kept (by its bytes) for the next call. False when nothing could decode
// it; a light frame with a cross is drawn then.
bool DrawSpreadsheetPicture(IRenderContext* ctx, const SpreadsheetPicture& picture, const Rect2Dd& target);

// `count` rows (columns) were inserted at `at` (removed where negative): the
// pictures standing on the sheet move with the cells under them.
void MoveSpreadsheetPictureAnchors(std::vector<SpreadsheetPicture>& pictures, bool columns, int at, int count);

// ===== IN FILES (the .xlsx and .ods readers and writers call these) =====
// .xlsx: a sheet's pictures are read with its charts (ReadXlsxSheetCharts)
// and written into the same drawing part (WriteXlsxCharts), their bytes as
// xl/media/imageN.<extension> with a Default content type for each
// extension.

// .ods: the pictures of content.xml - a draw:frame holding a draw:image in a
// table's table:shapes or in one of its cells - added to the sheet of the
// table's name. `readPart` reads an entry of the package ("" when it has
// none).
void ReadOdsPictures(UltraCanvasSpreadsheet& workbook, const std::string& contentXml,
                     const std::function<std::string(const std::string&)>& readPart);
// .ods: `sheet`'s pictures as draw:frame elements for its table:shapes,
// their z-index counting on from `zIndex`; each picture's bytes are added to
// `files` as ("Pictures/imageN.<extension>", bytes), N counting on from the
// files already there.
std::string WriteOdsSheetPictureFrames(const SpreadsheetSheet& sheet,
                                       std::vector<std::pair<std::string, std::string>>& files, int& zIndex);
// .ods: the manifest's entries for `files`.
std::string OdsPictureManifestEntries(const std::vector<std::pair<std::string, std::string>>& files);

} // namespace UltraCanvas

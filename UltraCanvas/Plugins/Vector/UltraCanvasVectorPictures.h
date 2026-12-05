// UltraCanvas/Plugins/Vector/UltraCanvasVectorPictures.h
// What the Vector plugin's writers need of a picture and of a ClipView.
//
// A VectorImage holds its picture as file bytes - EmbeddedData, a "data:"
// URI (SVG, CorelDRAW, a picture placed in ArtCreator) or a path to the
// file - and each writer that stores pixels (PDF, EPS, EMF, WMF) wants them
// decoded, the same way the renderer decodes them for the screen. A
// ClipView shows its contents through the union of its keyholes' outlines
// (VectorRenderer::RenderClipView); the writers that clip need each
// keyhole as a path, in its own space, as the renderer builds it.
//
// Two of these need the UltraCanvas core - DecodePicture (UCImage) and
// LoadPictureFile (UltraCanvasFileLoader) - and are defined apart from the
// rest: in UltraCanvasVectorPictureDecode.cpp, which the Vector plugin
// builds, or in UltraCanvasVectorPictureDecodeNone.cpp, which a target that
// compiles a writer without the core (UltraFIBU prints invoices on a
// headless server) builds instead. With the stand-in nothing decodes and no
// file is read: a writer keeps the JPEGs it can pass through as they are
// and reports the other pictures as skipped.
// Version: 1.0.0 - PictureBytes, DecodePicture, LoadPictureFile, JpegSize, PictureDib, Ascii85,
//                  OutlineSegs, TurnPicture
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"
#include "DataFormats/UltraCanvasVectorPathOps.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace VectorConverter {

// A picture's file bytes and MIME type: EmbeddedData, a base64 "data:" URI,
// or the file Source names. False when there are none.
bool PictureBytes(const VectorStorage::VectorImage& image, std::vector<uint8_t>& bytes, std::string& mime);

// True for JPEG bytes (by type or by the FF D8 FF signature).
bool IsJpeg(const std::vector<uint8_t>& bytes, const std::string& mime);

// A JPEG's size and colour components from its frame header; false when
// none is found.
bool JpegSize(const std::vector<uint8_t>& bytes, int& width, int& height, int& components);

// A decoded picture: straight (not premultiplied) RGBA, the top row first.
struct PicturePixels {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    bool opaque = true;    // every pixel's alpha 255
};

// The bytes decoded (any format UCImage reads); false when they do not, or
// in a build with the headless stand-in.
bool DecodePicture(const std::vector<uint8_t>& bytes, PicturePixels& out);

// The bytes of the picture file at `path` (UTF-8), through
// UltraCanvasFileLoader; false when it cannot be read, or in a build with
// the headless stand-in.
bool LoadPictureFile(const std::string& path, std::vector<uint8_t>& bytes);

// The picture as it shows when `transform` (its bounds' space to the page)
// turns or shears it, for a format that can only stretch a picture upright
// (or whose readers only do): resampled into the upright box around it,
// clear outside the picture, at the picture's own resolution (two pixels a
// point at least) and at most `mostSide` pixels a side. `box` gets that box
// on the page.
void TurnPicture(const PicturePixels& picture, const Rect2Dd& bounds, const VectorStorage::Matrix3x3& transform,
                 PicturePixels& turned, Rect2Dd& box, int mostSide = 2048);

// A device-independent bitmap for a Windows metafile: the 40-byte
// BITMAPINFOHEADER and the rows, the bottom one first, each padded to four
// bytes. 24-bit with the transparency, and `opacity`, flattened toward
// white (for a record with no alpha); or with `alpha` 32-bit BGRA
// premultiplied, as AlphaBlend takes it.
void PictureDib(const PicturePixels& pixels, bool alpha, double opacity,
                std::vector<uint8_t>& header, std::vector<uint8_t>& bits);

// ASCII85 (PostScript's ASCII85Decode), in lines of at most 72 characters,
// with the "~>" end marker. No line starts with '%', which a DSC reader
// would take for a comment.
std::string Ascii85(const uint8_t* data, size_t size);

// An element's outline in its own space, as a ClipView keyhole is built
// (VectorRenderer::BuildElementPath): rectangles (rounded too), circles,
// ellipses, lines, polylines, polygons and paths. Empty for any other kind.
std::vector<PathOps::FlatSeg> OutlineSegs(const VectorStorage::VectorElement& element);

} // namespace VectorConverter
} // namespace UltraCanvas

// include/DataFormats/UltraCanvasVectorFractal.h
// Fractal clouds for vector drawings: Xara's fractal fill and fractal
// transparency. A cloud is a tileable plasma (diamond-square on a wrapped
// grid) made from a seed, so the same parameters always give the same
// cloud. It is kept in the drawing as a bitmap fill - a picture in a
// PatternData - with the parameters beside it (PatternData::Fractal), so
// every renderer and writer that knows bitmap fills shows it, and a
// writer with fractal fills of its own (XAR) can write the parameters.
//
// The cloud is the same kind as Xara's, not the same pixels: Xara's
// generator is its own, and a file read here shows a cloud of the file's
// seed, roughness and colours that differs in detail.
//
// Version: 1.0.0
// Last Modified: 2026-11-29
// Author: UltraCanvas Framework
#pragma once

#include "DataFormats/UltraCanvasVectorStorage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace VectorStorage {

// The cloud's grey values, `size` x `size` (rounded up to a power of two
// between 16 and 1024), row by row, 0 (dark) to 255 (light). It tiles:
// the right edge runs on into the left, the bottom into the top.
std::vector<uint8_t> FractalCloudValues(const FractalParameters& params, int& size);

// The cloud tinted from params.StartColour to params.EndColour, as a PNG
// "data:" URI a VectorImage holds; `size` receives its pixels a side.
std::string FractalCloudPicture(const FractalParameters& params, int& size);

// A fractal fill: the cloud as a bitmap fill whose tile has its top-left,
// top-right and bottom-left corners where given (in the filled element's
// space), with the parameters kept in PatternData::Fractal.
PatternData MakeFractalFill(const FractalParameters& params, const Point2Dd& topLeft,
                            const Point2Dd& topRight, const Point2Dd& bottomLeft);

// The same pattern made again from new parameters, its tile where it was.
// False when `pattern` has no tile.
bool RemakeFractalFill(PatternData& pattern, const FractalParameters& params, const Rect2Dd& bounds);

// A transparency that is a fractal cloud: the cloud in grey (black to
// white) as TransparencyShape::Picture, black at `darkLevel`, white at
// `lightLevel` (0 opaque, 1 clear).
TransparencyData MakeFractalTransparency(const FractalParameters& params, float darkLevel, float lightLevel,
                                         const Point2Dd& topLeft, const Point2Dd& topRight,
                                         const Point2Dd& bottomLeft);

} // namespace VectorStorage
} // namespace UltraCanvas

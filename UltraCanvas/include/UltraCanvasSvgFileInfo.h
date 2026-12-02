// include/UltraCanvasSvgFileInfo.h
// What an SVG file says about itself, for a details panel: the size its
// root element gives (with its units, or none - a drawing that only has a
// view box fits wherever it is put), the view box, the program that wrote
// it, and its metadata - <title>, <desc> and the RDF block in <metadata>
// (Dublin Core and Creative Commons, as Inkscape writes them). A rasterizing
// loader reports none of this: it hands over a rendering, whose pixel size,
// channels and 72 dpi are its own choice, not the file's.
// Plain C++ and tinyxml2 (miniz for .svgz) - no libvips.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

struct SvgFileInfo {
    // False when the text is no well-formed XML with an <svg> root.
    bool valid = false;
    // The root's width / height as written ("120mm", "321", "100%"); empty
    // when not given.
    std::string width, height;
    // The view box: min-x, min-y, width, height. hasViewBox false when the
    // root has none (or a malformed one).
    bool hasViewBox = false;
    double viewBox[4] = { 0, 0, 0, 0 };
    // The program that wrote the file ("Inkscape 1.3.2", "Adobe Illustrator
    // 27.0.0"), from its attributes or its comment; empty when it says nothing.
    std::string generator;
    // Metadata as a person reads it, in the file's order: "Title", "Description",
    // "Creator", "Rights", "Licence", "Date", "Keywords", ... An unknown RDF
    // property keeps its "prefix:Name". Empty when the file carries none.
    std::vector<std::pair<std::string, std::string>> metadata;
};

// From the file (.svg, or gzip-compressed .svgz). Reads at most 16 MB.
SvgFileInfo ReadSvgFileInfo(const std::string& path);
// From the text of an SVG document.
SvgFileInfo ParseSvgFileInfo(const std::string& xml);

// The drawing's own size as a person reads it: "120 x 80 mm", "321 x 208 px"
// (a number without a unit is a CSS pixel), "not set - it scales to fit"
// when width / height are missing or relative (a percentage). Empty for an
// invalid file.
std::string DescribeSvgSize(const SvgFileInfo& info);
// The view box as "321 x 208" (with its origin when that is not 0, 0:
// "from 10, 20, 321 x 208"); empty when there is none.
std::string DescribeSvgViewBox(const SvgFileInfo& info);

} // namespace UltraCanvas

// Tests/OfficeSvgPngCopyStandIn.cpp
// OfficeSvgPngCopy (core/UltraCanvasOfficeClipboard.cpp) for the tests that
// build the Word formats without the image pipeline (WordFormatsTest,
// LaTeXDocumentTest): no drawing, a fixed small "copy" - the PNG signature and
// a marker - so the .docx writer's two parts and its blip can be checked.
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#include "UltraCanvasOfficeClipboard.h"

namespace UltraCanvas {

bool OfficeSvgPngCopy(const std::vector<uint8_t>& svg, double, double, std::vector<uint8_t>& png) {
    png.clear();
    if (svg.empty()) return false;
    png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 'c', 'o', 'p', 'y'};
    return true;
}

} // namespace UltraCanvas

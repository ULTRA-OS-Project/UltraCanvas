// UltraCanvas/Plugins/Vector/UltraCanvasVectorPictureDecodeNone.cpp
// The headless stand-in for UltraCanvasVectorPictureDecode.cpp, for a
// target that compiles a writer without the UltraCanvas core (UltraFIBU's
// invoice print): nothing decodes and no picture file is read, so a writer
// keeps the JPEGs it can pass through unchanged and reports the rest as
// skipped. Never linked together with the real one - the Vector plugin
// builds that, and such a target does not link the plugin.
// Version: 1.0.0 - DecodePicture, LoadPictureFile that do nothing
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasVectorPictures.h"

namespace UltraCanvas {
namespace VectorConverter {

bool DecodePicture(const std::vector<uint8_t>&, PicturePixels&) { return false; }

bool LoadPictureFile(const std::string&, std::vector<uint8_t>&) { return false; }

} // namespace VectorConverter
} // namespace UltraCanvas

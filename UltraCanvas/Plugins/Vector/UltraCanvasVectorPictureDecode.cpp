// UltraCanvas/Plugins/Vector/UltraCanvasVectorPictureDecode.cpp
// The two picture services of UltraCanvasVectorPictures.h that need the
// UltraCanvas core: decoding a picture (UCImage, as the renderer decodes it
// for the screen) and reading a picture kept as a path
// (UltraCanvasFileLoader). A target that compiles a writer without the core
// builds UltraCanvasVectorPictureDecodeNone.cpp instead.
// Version: 1.0.0 - DecodePicture, LoadPictureFile
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework

#include "UltraCanvasVectorPictures.h"
#include "UltraCanvasImage.h"         // UCImage
#include "UltraCanvasFileLoader.h"    // LoadFile: a picture kept as a path

#include <algorithm>

namespace UltraCanvas {
namespace VectorConverter {

bool DecodePicture(const std::vector<uint8_t>& bytes, PicturePixels& out) {
    if (bytes.empty()) return false;
    auto decoded = UCImage::LoadFromMemory(bytes);
    auto pm = decoded ? decoded->GetPixmap() : nullptr;
    if (!pm || !pm->IsValid()) return false;
    out.width = pm->GetWidth();
    out.height = pm->GetHeight();
    if (out.width <= 0 || out.height <= 0) return false;
    out.rgba.resize(static_cast<size_t>(out.width) * out.height * 4);
    out.opaque = true;
    uint8_t* o = out.rgba.data();
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x, o += 4) {
            const uint32_t px = pm->GetPixel(x, y);   // premultiplied ARGB
            const uint32_t a = px >> 24;
            o[3] = static_cast<uint8_t>(a);
            if (a != 255) out.opaque = false;
            if (a == 0) { o[0] = o[1] = o[2] = 0; continue; }
            o[0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((px >> 16) & 0xFF) * 255 / a));
            o[1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((px >> 8) & 0xFF) * 255 / a));
            o[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (px & 0xFF) * 255 / a));
        }
    return true;
}

bool LoadPictureFile(const std::string& path, std::vector<uint8_t>& bytes) {
    const auto r = UltraCanvasFileLoader::LoadFile(path);
    if (!r.success) return false;
    bytes = r.bytes;
    return !bytes.empty();
}

} // namespace VectorConverter
} // namespace UltraCanvas

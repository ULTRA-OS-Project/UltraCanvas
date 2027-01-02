// core/IODeviceManager/UltraCanvasIODeviceScannerImage.cpp
// A scanned page as a pixmap and as a PixelFX image. See the header.
// Author: UltraCanvas Framework / ULTRA OS

#include "IODeviceManager/UltraCanvasIODeviceScannerImage.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace UltraCanvas {

std::shared_ptr<UCPixmapCairo> ScannedImageToPixmap(const ScannedImage& page) {
    const ScannedImage plain = page.To8Bit();
    if (!plain.IsValid()) return nullptr;

    auto pixmap = std::make_shared<UCPixmapCairo>(plain.width, plain.height, true);
    uint32_t* out = pixmap->GetPixelData();
    if (!out) return nullptr;

    // An opaque pixmap's pixels are 0xFFRRGGBB in the machine's byte order,
    // rows one after another.
    const uint8_t* in = plain.data.data();
    const size_t count = static_cast<size_t>(plain.width) * static_cast<size_t>(plain.height);
    for (size_t i = 0; i < count; ++i) {
        const uint32_t r = *in++;
        const uint32_t g = plain.channels == 3 ? *in++ : r;
        const uint32_t b = plain.channels == 3 ? *in++ : r;
        out[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    pixmap->MarkDirty();
    return pixmap;
}

#ifdef HAS_LIBVIPS
PixelFX::PFXImage ScannedImageToPixelFX(const ScannedImage& page) {
    const bool deep = page.bitsPerSample == 16;
    // To8Bit() also answers whether the buffer is as long as the page claims.
    const ScannedImage plain = page.To8Bit();
    if (!plain.IsValid()) return PixelFX::PFXImage();

    // libvips reads rows with no padding.
    std::vector<uint8_t> packed;
    if (deep) {
        const size_t row =
            static_cast<size_t>(page.width) * static_cast<size_t>(page.channels) * 2;
        packed.resize(row * static_cast<size_t>(page.height));
        for (int y = 0; y < page.height; ++y) {
            std::memcpy(packed.data() + row * static_cast<size_t>(y),
                        page.data.data() + static_cast<size_t>(page.bytesPerLine) *
                                               static_cast<size_t>(y),
                        row);
        }
    }
    const std::vector<uint8_t>& pixels = deep ? packed : plain.data;

    const VipsInterpretation meaning =
        plain.channels == 3 ? (deep ? VIPS_INTERPRETATION_RGB16 : VIPS_INTERPRETATION_sRGB)
                            : (deep ? VIPS_INTERPRETATION_GREY16 : VIPS_INTERPRETATION_B_W);
    try {
        // The C function, which copies: VImage::new_from_memory only points at
        // the buffer, copy_memory() on that is no copy at all, and the C++
        // new_from_memory_copy is missing before libvips 8.13.
        VipsImage* owned = vips_image_new_from_memory_copy(
            pixels.data(), pixels.size(), plain.width, plain.height, plain.channels,
            deep ? VIPS_FORMAT_USHORT : VIPS_FORMAT_UCHAR);
        if (!owned) {
            vips_error_clear();
            return PixelFX::PFXImage();
        }
        vips::VImage image(owned);      // takes the reference over
        vips::VOption* header = vips::VImage::option()->set("interpretation", meaning);
        if (page.resolutionDpi > 0) {
            // libvips counts pixels a millimetre.
            header->set("xres", page.resolutionDpi / 25.4)
                ->set("yres", page.resolutionDpi / 25.4);
        }
        return PixelFX::PFXImage(image.copy(header));
    } catch (const vips::VError&) {
        return PixelFX::PFXImage();
    }
}
#endif

}  // namespace UltraCanvas

// Apps/ArtCreator/ArtCreatorPictureEffects.cpp
// Bitmap > Picture Effects: see ArtCreatorPictureEffects.h.
// Version: 1.0.0
// Last Modified: 2026-11-29
// Author: UltraCanvas Framework

#include "ArtCreatorPictureEffects.h"

#include "UltraCanvasImage.h"
#include "UltraCanvasClipboardDib.h"   // EncodePng
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

namespace UltraCanvas {

std::string ArtPictureEffectName(ArtPictureEffect effect) {
    switch (effect) {
        case ArtPictureEffect::Brightness: return Tr("Brightness");
        case ArtPictureEffect::Contrast: return Tr("Contrast");
        case ArtPictureEffect::Saturation: return Tr("Saturation");
        case ArtPictureEffect::Blur: return Tr("Blur");
        case ArtPictureEffect::Sharpen: return Tr("Sharpen");
        case ArtPictureEffect::Greyscale: return Tr("Greyscale");
        case ArtPictureEffect::Invert: return Tr("Invert");
        case ArtPictureEffect::Sepia: return Tr("Sepia");
        default: return std::string();
    }
}

bool ArtPictureEffectHasAmount(ArtPictureEffect effect) {
    return effect != ArtPictureEffect::Greyscale && effect != ArtPictureEffect::Invert;
}

int ArtPictureEffectDefaultAmount(ArtPictureEffect effect) {
    switch (effect) {
        case ArtPictureEffect::Brightness: case ArtPictureEffect::Contrast: case ArtPictureEffect::Saturation: return 20;
        case ArtPictureEffect::Blur: return 10;
        case ArtPictureEffect::Sharpen: return 50;
        case ArtPictureEffect::Sepia: return 100;
        default: return 0;
    }
}

bool ArtDecodePicture(const std::vector<uint8_t>& bytes, ArtRgba& out) {
    auto image = UCImage::LoadFromMemory(bytes);
    auto pm = image ? image->GetPixmap() : nullptr;
    if (!pm || !pm->IsValid()) return false;
    out.width = pm->GetWidth();
    out.height = pm->GetHeight();
    if (out.width <= 0 || out.height <= 0) return false;
    out.pixels.resize(static_cast<size_t>(out.width) * out.height * 4);
    uint8_t* o = out.pixels.data();
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x, o += 4) {
            const uint32_t p = pm->GetPixel(x, y);   // premultiplied ARGB
            const uint32_t a = p >> 24;
            o[3] = static_cast<uint8_t>(a);
            if (a == 0) { o[0] = o[1] = o[2] = 0; continue; }
            o[0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 16) & 0xFF) * 255 / a));
            o[1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((p >> 8) & 0xFF) * 255 / a));
            o[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (p & 0xFF) * 255 / a));
        }
    return true;
}

bool ArtEncodePng(const ArtRgba& image, std::vector<uint8_t>& png) {
    ClipboardDib::RgbaImage rgba;
    rgba.width = image.width;
    rgba.height = image.height;
    rgba.pixels = image.pixels;
    return ClipboardDib::EncodePng(rgba, png);
}

namespace {
    uint8_t Clamp8(double v) { return static_cast<uint8_t>(std::clamp(std::lround(v), 0L, 255L)); }

    // The colour channels blurred with alpha weighting (premultiplied while
    // blurring), so transparent pixels do not bleed black into the edges.
    void BoxBlurPass(std::vector<float>& c, int w, int h, int r, bool horizontal) {
        if (r <= 0) return;
        std::vector<float> out(c.size());
        const int len = horizontal ? w : h, lines = horizontal ? h : w;
        for (int line = 0; line < lines; ++line)
            for (int ch = 0; ch < 4; ++ch) {
                auto at = [&](int i) -> float& {
                    i = std::clamp(i, 0, len - 1);
                    const int x = horizontal ? i : line, y = horizontal ? line : i;
                    return c[(static_cast<size_t>(y) * w + x) * 4 + ch];
                };
                double sum = 0;
                for (int i = -r; i <= r; ++i) sum += at(i);
                for (int i = 0; i < len; ++i) {
                    const int x = horizontal ? i : line, y = horizontal ? line : i;
                    out[(static_cast<size_t>(y) * w + x) * 4 + ch] = static_cast<float>(sum / (2 * r + 1));
                    sum += at(i + r + 1) - at(i - r);
                }
            }
        c.swap(out);
    }

    // A gaussian blur of sigma `sigma` pixels.
    void Blur(ArtRgba& img, double sigma) {
        if (!(sigma > 0.05) || img.width <= 0) return;
        const int w = img.width, h = img.height;
        std::vector<float> c(img.pixels.size());
        for (size_t i = 0; i < img.pixels.size(); i += 4) {
            // premultiplied: colour x coverage (0..255 each)
            const float a = img.pixels[i + 3] / 255.0f;
            c[i] = img.pixels[i] * a; c[i + 1] = img.pixels[i + 1] * a; c[i + 2] = img.pixels[i + 2] * a;
            c[i + 3] = img.pixels[i + 3];
        }
        bool done = false;
#ifdef HAS_LIBVIPS
        try {
            PixelFX::PFXImage in = PixelFX::Conversion::FromMemory(c.data(), w, h, 4, PixelFX::BandFormat::FmtFloat);
            PixelFX::PFXImage out = PixelFX::Conversion::CastFloat(PixelFX::Convolution::GaussianBlur(in, sigma));
            const std::vector<uint8_t> raw = PixelFX::Conversion::ToMemory(out);
            if (raw.size() == c.size() * sizeof(float)) {
                std::memcpy(c.data(), raw.data(), raw.size());
                done = true;
            }
        } catch (...) {}
#endif
        if (!done) {
            // Three box passes come close to a gaussian.
            const int r = std::max(1, static_cast<int>(std::lround(sigma * 0.94)));
            for (int pass = 0; pass < 3; ++pass) {
                BoxBlurPass(c, w, h, r, true);
                BoxBlurPass(c, w, h, r, false);
            }
        }
        for (size_t i = 0; i < img.pixels.size(); i += 4) {
            const float a = c[i + 3];
            img.pixels[i + 3] = Clamp8(a);
            if (a < 0.5f) { img.pixels[i] = img.pixels[i + 1] = img.pixels[i + 2] = 0; continue; }
            // Back from premultiplied: the colour over the blurred coverage.
            const float k = 255.0f / a;
            img.pixels[i] = Clamp8(c[i] * k);
            img.pixels[i + 1] = Clamp8(c[i + 1] * k);
            img.pixels[i + 2] = Clamp8(c[i + 2] * k);
        }
    }
}

void ArtApplyPictureEffect(ArtRgba& img, ArtPictureEffect effect, int amount) {
    const size_t n = img.pixels.size();
    uint8_t* p = img.pixels.data();
    const double t = amount / 100.0;
    switch (effect) {
        case ArtPictureEffect::Brightness:
            for (size_t i = 0; i < n; i += 4)
                for (int c = 0; c < 3; ++c) p[i + c] = Clamp8(p[i + c] + t * 255.0);
            break;
        case ArtPictureEffect::Contrast: {
            const double k = t >= 0 ? 1.0 + t * 3.0 : 1.0 + t;   // up to 4x, down to flat grey
            for (size_t i = 0; i < n; i += 4)
                for (int c = 0; c < 3; ++c) p[i + c] = Clamp8((p[i + c] - 127.5) * k + 127.5);
            break;
        }
        case ArtPictureEffect::Saturation: {
            const double k = 1.0 + t;
            for (size_t i = 0; i < n; i += 4) {
                const double grey = 0.2126 * p[i] + 0.7152 * p[i + 1] + 0.0722 * p[i + 2];
                for (int c = 0; c < 3; ++c) p[i + c] = Clamp8(grey + (p[i + c] - grey) * k);
            }
            break;
        }
        case ArtPictureEffect::Greyscale:
            for (size_t i = 0; i < n; i += 4) {
                const uint8_t grey = Clamp8(0.2126 * p[i] + 0.7152 * p[i + 1] + 0.0722 * p[i + 2]);
                p[i] = p[i + 1] = p[i + 2] = grey;
            }
            break;
        case ArtPictureEffect::Invert:
            for (size_t i = 0; i < n; i += 4)
                for (int c = 0; c < 3; ++c) p[i + c] = static_cast<uint8_t>(255 - p[i + c]);
            break;
        case ArtPictureEffect::Sepia:
            for (size_t i = 0; i < n; i += 4) {
                const double r = p[i], g = p[i + 1], b = p[i + 2];
                const double sr = 0.393 * r + 0.769 * g + 0.189 * b;
                const double sg = 0.349 * r + 0.686 * g + 0.168 * b;
                const double sb = 0.272 * r + 0.534 * g + 0.131 * b;
                p[i] = Clamp8(r + (sr - r) * t);
                p[i + 1] = Clamp8(g + (sg - g) * t);
                p[i + 2] = Clamp8(b + (sb - b) * t);
            }
            break;
        case ArtPictureEffect::Blur:
            // 0..100 -> 0..20 pixels
            Blur(img, std::max(0, amount) * 0.2);
            break;
        case ArtPictureEffect::Sharpen: {
            // Unsharp masking: the picture pushed away from a blur of itself.
            ArtRgba blurred = img;
            Blur(blurred, 1.5);
            const double k = std::max(0, amount) / 50.0;   // 0..2
            for (size_t i = 0; i < n; i += 4)
                for (int c = 0; c < 3; ++c) p[i + c] = Clamp8(p[i + c] + (p[i + c] - blurred.pixels[i + c]) * k);
            break;
        }
        default:
            break;
    }
}

} // namespace UltraCanvas

// Apps/ArtCreator/ArtCreatorPictureEffects.h
// Bitmap > Picture Effects: adjustments to a picture in the drawing, made to
// its pixels (the picture is replaced, one undo step). Brightness, contrast,
// saturation, greyscale, invert and sepia are worked out on the pixels
// themselves, leaving the transparency as it is; blur and sharpen use
// PixelFX's gaussian blur where the build has libvips, and a box blur
// otherwise.
// Version: 1.0.0
// Last Modified: 2026-11-29
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {

enum class ArtPictureEffect { Brightness, Contrast, Saturation, Blur, Sharpen, Greyscale, Invert, Sepia, Count };

// The effect's name in the language in force, and whether it takes an
// amount (-100..100 for the first three, 0..100 for the rest).
std::string ArtPictureEffectName(ArtPictureEffect effect);
bool ArtPictureEffectHasAmount(ArtPictureEffect effect);
// The amount an effect starts at in the dialog.
int ArtPictureEffectDefaultAmount(ArtPictureEffect effect);

// Straight (not premultiplied) RGBA, row by row.
struct ArtRgba {
    int width = 0, height = 0;
    std::vector<uint8_t> pixels;
};

// The picture's bytes (any type UCImage reads) as RGBA; false when they do
// not decode.
bool ArtDecodePicture(const std::vector<uint8_t>& bytes, ArtRgba& out);
// RGBA as PNG bytes.
bool ArtEncodePng(const ArtRgba& image, std::vector<uint8_t>& png);
// The effect applied to `image` in place.
void ArtApplyPictureEffect(ArtRgba& image, ArtPictureEffect effect, int amount);

} // namespace UltraCanvas

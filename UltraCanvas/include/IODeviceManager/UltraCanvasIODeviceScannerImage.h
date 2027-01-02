// include/IODeviceManager/UltraCanvasIODeviceScannerImage.h
// A scanned page as a picture the rest of UltraCanvas works with.
//
// ScannedImage is what a driver hands over: one, eight or sixteen bits, grey
// or colour, padded rows. This is the one place that turns it into a pixmap to
// draw and a PixelFX image to work on and save, so an application does not
// write that conversion again - and does not lose the page's resolution in
// it, which is what says how large the page is on paper.
//
// Kept out of UltraCanvasIODeviceScannerTypes.h, which needs no picture
// library.
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "UltraCanvasIODeviceScannerTypes.h"
#include "UltraCanvasImage.h"

#include <memory>

#ifdef HAS_LIBVIPS
#include "PixelFX/PixelFX.h"
#endif

namespace UltraCanvas {

// The page to draw, opaque, one pixel for one pixel. Null for a page that is
// not valid.
std::shared_ptr<UCPixmapCairo> ScannedImageToPixmap(const ScannedImage& page);

#ifdef HAS_LIBVIPS
// The page to work on and to save: one band for grey, three for colour, 16
// bits a sample where the page has them and 8 otherwise, with the page's
// resolution in it. It holds its own copy of the pixels. An empty image
// (IsValid() false) for a page that is not valid.
PixelFX::PFXImage ScannedImageToPixelFX(const ScannedImage& page);
#endif

}  // namespace UltraCanvas

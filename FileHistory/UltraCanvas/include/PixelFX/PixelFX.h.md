# UltraCanvas/include/PixelFX/PixelFX.h

- **1.7.0** (2026-12-29) Colour::Tint: a picture in the hue of one colour, its lightness kept
- **1.6.1** FromFile / FromBuffer / FileIO::Load say they read a picture as stored; a reader that shows or processes it applies UltraCanvasFileLoader::OrientDecodedImage
- **1.6.0** PXImageFileInfo: fileBitsPerSample, paletteBitDepth, resolutionFromFile; hasAlpha from libvips (CMYK is no alpha)
- **1.5.1** Conversion::FromMemory(const void*, ...) is defined (the definition took void*)
- **1.5.0** LoadPdf takes the password of a protected PDF
- **1.4.0** GetSupportedLoadFormats / GetSupportedSaveFormats are FileLoader's lists
- **1.3.0**

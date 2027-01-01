# UltraCanvas/libspecific/Cairo/ImageCairo.h

- **1.12.0** (2026-11-01) UCImageRaster::FinishImageMagickWarmUp: the warm-up ends before the process does
- **1.11.0** UCImageRaster::WarmUpImageMagickInBackground
- **1.10.0** UCPixmapCairo::IsOpaque, Init(w, h, opaque): a picture without an alpha channel is an RGB24 pixmap
- **1.9.0** FromBgra / FromRgba: a picture from pixels in memory, no decoding
- **1.7.0** VipsCanDecode: a loader that can decode here (HEIC / AVIF need libheif's decoder)
- **1.6.0** VipsCanEncode: a saver that can encode here (AVIF / HEIC need libheif's encoder)
- **1.6.0** ...and so is one that arrives as bytes (LoadFromMemory)
- **1.8.0** AdoptRasterBytes: a build without libvips reads PNG through cairo and JPEG, BMP, GIF through the bundled stb_image
- **1.5.0** An SVG libvips cannot load is read through the vector preview seam
- **1.4.0** GetFresh: the cached image checked against the file

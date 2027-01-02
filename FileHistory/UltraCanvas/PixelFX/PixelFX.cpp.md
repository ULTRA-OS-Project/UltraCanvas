# UltraCanvas/PixelFX/PixelFX.cpp

- **1.6.0** (2026-12-29) Colour::Tint
- **1.5.3** ReleaseCachedFiles may be called from several threads
- **1.5.2** MetadataToText: its table heads and "No metadata." through Tr
- **1.5.1** LoadPdf: on a libvips older than 8.13, which has no pdfload "password", a protected PDF opens through poppler-glib
- **1.5.0** LoadPdf: a protected PDF's password (pdfload "password")
- **1.4.0** GetSupportedLoadFormats / GetSupportedSaveFormats are FileLoader's lists, not a fixed one; SaveGif through libvips' GIF saver, the framework's where it has none
- **1.3.1** Generate::CopyBlank passes its 0.0 without braces (-Wbraced-scalar-init; the same new_from_image(double) call)
- **1.3.0**

- **MediaViewer Details: only what is true of the file.**
  - An SVG is described as a drawing (*Drawing information*): its own size
    with its units (`120 x 80 mm`, or *not set* when it only has a view box),
    the view box, the size it is shown at, the program that wrote it, and a
    Metadata section from `<title>`, `<desc>` and the RDF in `<metadata>`
    when there is any - no longer the rasterized copy's channels, alpha,
    72 dpi and loader. New `UltraCanvasSvgFileInfo.h` (`ReadSvgFileInfo`,
    `DescribeSvgSize`, `DescribeSvgViewBox`), `.svgz` included.
  - A file without embedded metadata gets no Metadata section, rather than
    one saying there is none; loader facts (*Bits per sample*, *Palette*, an
    animation's *Pages*) are not listed as metadata.
  - A GIF is *indexed* with its *Transparency* read from the file, not
    *Channels: 4, Alpha: yes* from libvips' four-band decoding; a palette
    PNG is *indexed* too; *Bits/channel* is the file's (a 1-bit or 16-bit
    PNG); *Alpha* is libvips' reading of the bands (a CMYK image's fourth
    band is no alpha); *Resolution* only when the file sets one (a PNG
    without pHYs is no "72 dpi"), a whole number shown whole (`72 dpi`, not
    `71.98`).
  - A video whose header was not read gets no empty *Video* / *Audio*
    sections.
  - `PixelFX::PXImageFileInfo`: `fileBitsPerSample`, `paletteBitDepth`,
    `resolutionFromFile`; `hasAlpha` from `VImage::has_alpha`.

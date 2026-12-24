- **`SaveFileDialog` asks for a picture's settings after the system's save window.**
  The platforms' and the browser's save windows have no *Settings* button, so
  a program that uses them had no way to choose a quality or a size, and no
  preview, unless it opened the settings itself. `UltraCanvasFileLoader` now
  does: when the file has a name of a bitmap type and the caller gave the
  picture's size (`SetImageSize`, `SetDrawingSize`), the save settings open
  with the preview. Cancel there cancels the save.
  - `UltraCanvasFileLoader::AskSaveSettings(options, path, onDone)` is that step
    alone, for a program that asks for the name its own way.
- ***Keep transparency* for every format that can hold it.** The save settings
  had it for PNG, WebP, AVIF, HEIF, GIF, TIFF and JPEG XL. JPEG 2000, BMP,
  Windows icon, QOI, TGA, OpenEXR, Photoshop, SGI and Farbfeld have it now too:
  off, the picture is laid on white.
  In a BMP it is off until it is ticked: most programs show a BMP's
  see-through parts black. `UCRasterDocument::SaveToFile` keeps a BMP's
  transparency when it is asked for; it always wrote one on white, whatever
  the options said.
- **A PPM or Radiance HDR file of a see-through picture is on white**, not on
  black, whichever program writes it, as a JPEG is.

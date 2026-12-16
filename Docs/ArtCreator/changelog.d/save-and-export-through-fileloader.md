- **Export asks a bitmap type's size and settings.** ArtCreator uses the
  system's save window, which has no Settings button, so a drawing exported
  as PNG, JPEG, WebP ... was always written at the page's size at 96 DPI
  with whatever settings were stored. Once the system's window has the name
  of a bitmap type, FileLoader's settings window now follows: the size (the
  page's to begin with, an icon's its own; a drawing is sharp at any) and
  the format's settings - JPEG quality, PNG compression. Cancel there writes
  nothing.
- **An export is a copy.** Exporting to a type ArtCreator can also open -
  the proposed PDF, an SVG - made that file the drawing's own: the tab took
  its name and the next Save wrote the PDF again instead of the drawing.
  The drawing now stays the file it was; the status bar says what was
  exported.
- **Export opens on the proposed name's type.** The name (`drawing.pdf`, an
  icon's `.png`) was set after the types were added, so the type list began
  with the alphabet's first vector type and not the one the name ends in.
- **Open and Save As take their file types from FileLoader alone.** Save As
  kept a list of its own (XAR, SVG, DXF, EMF, WMF) and Open two extra filters
  (SVG, Xara) beside the one FileLoader fills: a writer added by a plugin was
  not offered. Save As now lists every vector type this build writes, each
  under FileLoader's name for it, the proposed name's type first.

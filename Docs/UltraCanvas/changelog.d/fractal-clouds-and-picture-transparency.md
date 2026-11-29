- **Fractal clouds and picture transparency.** `DataFormats/UltraCanvasVectorFractal.h`
  makes Xara-style fractal clouds - a tileable plasma from a seed, its
  graininess, gravity and squash (`FractalCloudValues`, `FractalCloudPicture`)
  - and keeps one in a drawing as a bitmap fill with its parameters beside it
  (`PatternData::Fractal`, `MakeFractalFill`, `RemakeFractalFill`). A new
  transparency shape, `TransparencyShape::Picture` with
  `TransparencyData::Picture`, takes a picture's brightness as the level
  between its two stops (`MakeFractalTransparency` builds one from a cloud);
  the renderer draws it as a mask (`PictureTransparencyMask`).
  `TransparencyData::IsGradient` now counts the three ramps only;
  `IsPicture` and `IsMasked` are new. `Tests/VectorFractalTest.cpp`.
- **XAR: fractal fills and bitmap / fractal / noise transparency both ways.**
  The reader skipped a fractal fill's parameters and read it as its first
  colour, and read bitmap, fractal and noise transparency as flat; it now
  reads the seed, graininess, gravity, squash, resolution and tileable flag
  (`XARFillAttribute`, `XARTransparencyAttribute`) and makes fractal fills
  and picture transparencies of them. The writer writes `TAG_FRACTALFILL`,
  `TAG_FRACTALTRANSPARENTFILL` and `TAG_BITMAPTRANSPARENTFILL`.
- **`PixelFX::Conversion::FromMemory(const void*, ...)` is defined.** The
  definition took `void*`, a second overload, so a call to the declared one
  failed to link.

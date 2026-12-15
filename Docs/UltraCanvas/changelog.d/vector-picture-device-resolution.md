- **A picture in a drawing was drawn from a copy the size of its box, and
  zoomed in it was soft.** `VectorRenderer::RenderImage` handed the picture to
  `IRenderContext::DrawImage`, which asks for a pixmap the size of the
  rectangle it is given - and under the renderer that rectangle is in the
  drawing's units, not in device pixels. A 1920 pixel picture pasted onto an
  A4 page (fitted to 595 units) was a 595 pixel copy, and at 200 % that copy
  was stretched to 1190 pixels: blurred where the original is sharp, in the
  vector canvas (ArtCreator, the element view), in a drawing rasterized larger
  than a pixel a unit (`RasterizeVectorDocument`, a bitmap export) and in a
  print. The file kept the picture's own bytes throughout; only what was
  drawn was reduced.
  - The renderer now makes the pixmap for the size the picture has on the
    device (`DrawPicture`): the box's edges through the context's transform
    and its device scale, so the view's zoom, the element's own `Transform`,
    a turn and a HiDPI screen all count. It is the picture halved as often as
    still leaves a pixel for every device pixel - a zoom makes a new one only
    where it crosses a factor of two, the screen never reduces by more than
    that, and past the picture's own resolution its own pixels are drawn.
    One picture is never decoded larger than 64 megapixels.
  - Each picture keeps the pixmap it was last drawn from, so a frame at the
    same zoom decodes nothing, whatever the shared pixmap cache has evicted;
    past 256 MB the ones drawn longest ago are let go.
  - A picture named by a file path gets the same, keeping its proportions
    inside its box as before.
  - `Tests/VectorPictureZoomTest.cpp`: a picture of one-pixel stripes placed a
    quarter of its pixel size and drawn at four pixels a unit comes out pixel
    for pixel - by the view's scale, by its own transform, turned a quarter
    and from a file - stays striped at twice its pixels, and is an even grey
    at a quarter of them.

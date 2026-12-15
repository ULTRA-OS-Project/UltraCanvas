- **A picture in the paint surface was soft at 100 %.** `UltraCanvasPaintSurface`
  centred the image at (view - image) / 2 and kept the middle through a
  resize, both of which leave the image's corner on half a pixel whenever the
  difference is odd. Below 200 % the picture is drawn smoothed, so half a
  pixel off every pixel came out the mean of two: a pasted screenshot's text
  was blurred although the picture held every pixel. The image's corner is
  now put on a whole device pixel (`SnapOrigin`, at the screen's device
  scale) after every change of the view and before each paint, so a pixel of
  the picture is a pixel of the screen wherever the zoom makes them the same
  size. `RasterEditingTest` draws one-pixel stripes at 100 % in a view with
  an odd number of pixels to spare and finds each column its own black or
  white.

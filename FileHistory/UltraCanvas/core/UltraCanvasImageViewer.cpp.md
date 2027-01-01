# UltraCanvas/core/UltraCanvasImageViewer.cpp

- **1.4.0** (2026-12-27) ZoomPanImage: GetShownImageRect
- **1.3.0** ZoomPanImage: sharp pixels from SetSharpPixelsFrom on - the natural-size pixmap drawn with smoothing off, rather than one rasterised at the display size
- **1.2.0** ZoomPanImage: SetFitEnlarges, SetPanKeptInView (the pan clamped to the image's edges, applied after every drag, zoom and resize)
- **1.1.0** Animated images (GIF / animated WebP) now play in the lightbox — the zoom / pan surface steps them with a UCImageAnimationController and draws the controller's current frame, so zoom / pan apply to the live animation.

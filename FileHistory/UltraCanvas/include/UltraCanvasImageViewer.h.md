# UltraCanvas/include/UltraCanvasImageViewer.h

- **1.5.0** (2026-12-27) ZoomPanImage: GetShownImageRect, for marks a host draws over the picture
- **1.4.0** ZoomPanImage: a finger's drag pans the image; it never scrolls the view around it
- **1.3.0** ZoomPanImage: SetSharpPixelsFrom (each pixel a hard-edged square once enlarged that far, as a paint program shows it)
- **1.2.0** ZoomPanImage: SetFitEnlarges (a small image starts at its own size) and SetPanKeptInView (moves only while zoomed past the view, never off it); GetZoom
- **1.1.0** Animated images (GIF / animated WebP) now play in the lightbox — the zoom / pan surface steps them with a UCImageAnimationController, matching UltraCanvasImageElement.

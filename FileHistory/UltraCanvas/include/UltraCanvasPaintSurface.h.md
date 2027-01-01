# UltraCanvas/include/UltraCanvasPaintSurface.h

- **1.4.0** (2026-12-27) SetLoupeCrosshair: the diagonals run up to the pixel at the centre; the gap counts from that pixel's corners and is 0 unless asked for
- **1.3.1** the image is drawn from a whole device pixel: sharp at 100 % wherever it lies
- **1.3.0** a finger's drag on the surface paints; it never scrolls the view around it
- **1.2.1** a document change that moves the view reports it (onViewChanged)
- **1.2.0** a resized view keeps the image point at its centre and re-centres an image smaller than itself at once (FollowResize)
- **1.1.1** the surfaces showing one document share one marching-ants clock
- **1.1.0** loupe mode: a second surface that shows the pixels around a point magnified

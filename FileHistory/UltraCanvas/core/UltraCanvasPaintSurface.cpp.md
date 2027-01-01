# UltraCanvas/core/UltraCanvasPaintSurface.cpp

- **1.3.1** (2026-12-31) Space with Ctrl, Alt or Super is a shortcut (the next keyboard layout), not the hand
- **1.3.0** the loupe's diagonals run up to the corners of the image pixel at its centre, whatever its size on the screen, and never over it
- **1.2.2** the image is drawn from a whole device pixel (SnapOrigin): centred with an odd number of pixels to spare it lay half a pixel off and was soft at 100 %
- **1.2.1** a document change that moves the view (a pending resize, a new canvas size) reports it through onViewChanged
- **1.2.0** FollowResize: a resized view keeps the image point at its centre (and re-centres an image smaller than itself) at once, not at the next edit
- **1.1.1** the surfaces showing one document share one marching-ants clock
- **1.1.0** loupe mode: a second surface that shows the pixels around a point magnified

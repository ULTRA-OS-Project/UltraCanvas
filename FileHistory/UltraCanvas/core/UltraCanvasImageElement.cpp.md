# UltraCanvas/core/UltraCanvasImageElement.cpp

- **1.13.0** (2026-10-24) a press it does not use goes on to the parent (see the header)
- **1.12.0** SetMaskColor: the picture's coverage filled with one colour
- **1.11.0** LoadFromPixmap
- **1.10.0** a right-click goes to onContextMenu, never to onClick
- **1.9.1** OnEvent's switch says the events it ignores (default; -Wswitch)
- **1.9.0** SetBoxAspectRatio: a following height keeps the box's shape
- **1.8.0** the error placeholder shows after a failed load (it read the message from the image SetError had just replaced); SetTintColor tints the picture; LoadFromImage fires onImageLoaded / onImageLoadFailed
- **1.7.0** onHoverEnter / onHoverLeave
- **1.6.0** merged with main's 1.2.0 (a %-sized picture has no min-content width: it can shrink to nothing)
- **1.5.0** SetHeightFollowsWidth: a wider set width grows the height too
- **1.4.0** rounded corners (border-radius) clip the picture, inside the border
- **1.3.0** a repeating image (SetImageRepeat) is one pattern fill over the tiled area; drawn tile by tile where a backend has no patterns
- **1.2.0** an image positioned off-centre (SetImagePosition) is drawn into ImageDrawRect, clipped to the content box

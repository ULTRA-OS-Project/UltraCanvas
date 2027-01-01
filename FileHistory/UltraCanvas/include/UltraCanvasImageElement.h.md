# UltraCanvas/include/UltraCanvasImageElement.h

- **1.13.0** (2026-12-13) a press the image does not use (not clickable, not draggable, no context menu) goes on to its parent: a picture inside a card or a row no longer swallows the click meant for it
- **1.12.0** SetMaskColor: the picture drawn as a mask in one colour (its alpha kept), so a black line icon can be shown in the theme's ink; SetTintColor keeps its multiply
- **1.11.0** LoadFromPixmap: a picture already made (a file's icon or thumbnail)
- **1.10.0** onContextMenu: a right-click on the image (it no longer counts as a click)
- **1.9.0** SetBoxAspectRatio: the shape the box keeps when its height follows its width (an <img> with width and height)
- **1.8.0** an image to screen readers (name it with SetAccessibleName)
- **1.6.0** onHoverEnter / onHoverLeave
- **1.5.0** SetHeightFollowsWidth: a set width scales the height both ways
- **1.4.0** ImagePosition moved to UltraCanvasCommonTypes.h (FitImageRect)
- **1.3.0** SetImageRepeat: the image tiles across the element (either axis)
- **1.2.0** SetImagePosition: where the fitted image sits in the element

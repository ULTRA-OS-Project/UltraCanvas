# UltraCanvas/include/UltraCanvasVectorCanvas.h

- **1.8.0** (2026-12-30) the scrollbars in the theme's shape
- **1.7.0** scrollbars: one along the bottom and one down the right, each while the page is not all in view on its axis (SetShowScrollbars, GetHorizontalScrollbar, GetVerticalScrollbar); CanvasArea leaves them out
- **1.6.0** a finger's drag on the canvas is the canvas's; it never scrolls the view around it
- **1.5.0** follows the theme: the pasteboard and the rulers take the look (the page keeps its colour)
- **1.4.0** onFilesDroppedAt: dropped files with the document point they were dropped on
- **1.3.0** Make/Register descriptor: "vector-canvas" in the element registry, bundled or as a runtime module
- **1.2.0** ZoomToPageWidth: the page's width across the canvas area, the view's vertical position kept
- **1.1.1** the frame measures the lines' width (VectorEdit::PaintBounds), once per paint or hit test
- **1.1.0** Rotate mode: one object's own turned frame (SelectionFrame), a rotation handle from the centre (VectorRotationHandleStyle Dial / Stem), the frame hidden while turning (SetDraggedHandle), onHandleModeChanged and onRotationCenterChanged; a moved centre stays while the same objects stay selected
- **1.0.0**

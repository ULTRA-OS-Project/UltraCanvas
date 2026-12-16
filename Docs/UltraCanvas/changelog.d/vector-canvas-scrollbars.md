- **The vector canvas has scrollbars.** `UltraCanvasVectorCanvas` showed a
  page zoomed in past its area with no way to see how much lay outside it or
  to reach it but the Push tool, the middle button and shift + wheel. It now
  has a scrollbar along the bottom and one down the right (the framework's
  `UltraCanvasScrollbar`, in the application's scrollbar style and the
  theme's colours), each shown while the page - the drawing, for a document
  without a page size - is not all in view on its axis, and gone once it is.
  - A bar scrolls the page with 24 pixels of pasteboard round it from end to
    end; a view moved further out by hand is part of the range while it
    lasts. The thumb drags, a click on the track pages, the wheel over a bar
    scrolls it. The tool hears none of it, and a tool's own drag passing
    over a bar stays the tool's.
  - A bar that shows takes its track off `CanvasArea()`; `ZoomToPage`,
    `ZoomToRect` and `ZoomToPageWidth` fit into the area without them, since
    a page that fits needs none.
  - `SetShowScrollbars(false)` turns them off (on by default);
    `GetHorizontalScrollbar()` / `GetVerticalScrollbar()` give the bars.
  - `VectorEditTest` covers when each bar shows, where it lies, its range,
    scrolling by position, by the thumb and by the wheel, and that the tool
    is left out.

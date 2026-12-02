- **A finger's drag scrolls, on iOS and Android.** The first finger was only
  the mouse, so on a touchscreen a scroll view moved by its bar alone. Now the
  core (`UltraCanvasApplicationBase::HandleTouchScroll`, before
  `DispatchEvent` routes a press) turns a press that drags more than 10 pixels
  over a scroll view into scrolling:
  - the scroll view is the first element, from the one under the finger out
    through its parents, that can move the way the finger went, so an inner
    list at its top hands a downward drag to the page around it;
  - the press it began ends with a release far outside, so the button or row
    under the finger neither clicks nor stays pressed, and hover and tooltips
    are cleared;
  - a quick release flings the content on, slowing down; a press during the
    fling stops it and does nothing else; a second finger's arrival ends the
    scroll without a fling.

  `UCEvent::fromTouch` marks the mouse events the iOS and Android backends
  make from a finger; a mouse's or a trackpad's drag never scrolls. Elements
  gain `CanScrollByTouch` / `ScrollByTouch`, which a scroll view answers, and
  `ClaimsTouchDrag`, for an element whose own drag is the finger's.
  `UltraCanvasContainer` (with scrollbars), `UltraCanvasListView`,
  `UltraCanvasTreeView` and `UltraCanvasTextArea` scroll. A scrollbar, a
  slider along its axis, the paint surface, vector canvas, curve and gradient
  editors, map, slide editor, video timeline, zoom-pan image and file drag
  icon keep their drags. `Tests/TouchScrollTest.cpp` covers it on Linux, and
  the iOS simulator's UI check drags a list.

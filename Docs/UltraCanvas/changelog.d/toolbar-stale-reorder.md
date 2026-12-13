- **A toolbar item no longer sticks to the pointer after a press whose
  release went to another window.** With item reordering on
  (`EnableItemReordering`), a press on an item makes it a drag candidate
  until the release. When the press brought another window up over the
  pointer, as UltraDesktop's taskbar buttons do, the release went to that
  window. The next move over the bar then started a drag, with the mouse
  captured, and the bar swallowed every later press as the drag's end. The
  toolbar now ends such a press at the first move with no button held, and
  a new press always ends a drag still under way.
- **`UCEvent::heldButtons`**: a `MouseMove` carries the mouse buttons held
  as it moved (`UCMouseButton` values or'ed together) on Windows (`MK_*`)
  and X11 (the motion's state), and `-1` where the platform does not say.
- **`UltraCanvasButton::SetToggleOnRelease`**: a toggle button that changes,
  and calls `onToggle`, when the press ends over it, as a plain button
  clicks, instead of as it begins. A press that becomes a drag, or that ends
  off the button, changes nothing.

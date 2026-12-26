- **Fixed: a field that got the keyboard kept one or two sides of its border
  grey.** An element the layout places at a fraction of a pixel is drawn at a
  whole one, and what it asked to have drawn again could begin after its drawn
  edge or end before it. `InvalidateRect` now asks for every pixel the element is
  drawn on, in windows and in popups; so do moving and resizing.

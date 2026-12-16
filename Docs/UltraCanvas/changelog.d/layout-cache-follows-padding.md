- **A wrapping row in a scrolling container kept the height of one line
  fewer than it had.** A scrolling container that finds its scrollbar showing
  lays its children out a second time, with the bar's strip kept free. The
  layout engine answered that second pass from the first one's cache - the
  same rectangle, so the same key - and placed the children in the narrower
  content at the heights they had in the wider one: a row that wrapped into
  a third line there was two lines high, its last line over whatever
  followed. The cached state of a flex, grid or table container now belongs
  to the padding and border it was computed with as well
  (`LayoutComputed::TakeBox` / `BoxMatches`), so a change of either computes
  it again. `CSSLayoutBoxKeyTest` (the geometry) and
  `ContainerScrollbarWrapTest` (real containers) are new.

# UltraCanvas/core/UltraCanvasContainer.cpp

- **4.13.0** (2026-12-30) the room beside a scrollbar is ScrollbarStyle::Gutter(); a move off the bar reaches it; the corner between two bars stays empty
- **4.12.0** OnWheelTravel, ScrollByWheelTravel: a wheel event's measured travel scrolls by the container's scrollbars
- **4.11.2** a child of an unclipped container (clipChildren = false) is found under the pointer wherever it is drawn: one in the padding was drawn there and never hovered
- **4.11.1** FindElementAtPoint asks a child's Contains, not only its rectangle: a layer that answers in places, a separator or a spacer lets the rest through
- **4.11.0** ForgetDestroyedWindow: the children and the two scrollbars
- **4.10.0** a finger's drag scrolls it (CanScrollByTouch / ScrollByTouch), along the axes the wheel scrolls; a drag that starts on its scrollbar is the bar's
- **4.8.1** the wheel scrolls a container whose bar autoShowScrollbars showed, not only a forced one
- **4.7.0** with a vertical scrollbar showing, the children are laid out a track narrower: they were laid out across the full width and clipped a track short, so the right edge of every row (a right-aligned value, a slider's end) sat under the bar
- **4.3.3** a re-layout keeps the scroll position of a container scrolled to its end: UpdateScrollability set the ranges for a viewport measured with the scrollbars hidden too, which clamped the position a track short
- **4.3.2** AddSpacer's comment: the spacer keeps its size on the cross axis too (a set size outranks the container's stretch)
- **4.3.1** a scroll repaints 2px past the container's box, so the fringe of text at its edge is painted over (a dotted column beside scrolled text, slivers below it); FinishArrange
- **4.3.0** clipChildren = false draws children unclipped (overflow: visible)
- **4.2.0**

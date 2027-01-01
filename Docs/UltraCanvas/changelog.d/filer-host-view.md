- **A host can draw a display type of the Filer widget.** `SetHostView(type,
  view)` puts an element of the host's in place of the files while that type is
  chosen; it gets the mouse, and the keys before the widget does, and shares
  the widget's entries, selection, info bar and context menu
  (`OpenContextMenuAt`). The reserved `GourceTree` and `View3D` show their
  notice only where no host view is set. See *A display type the host draws* in
  `UltraCanvasFilerWidget.md`; `FilerHostViewTest` covers it.

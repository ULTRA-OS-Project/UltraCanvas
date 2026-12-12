- **`UltraCanvasFilerWidget::onFolderActivated`: a host can take over a
  folder opened in a file display.** Double-click or Enter on a folder (or on
  an archive the widget browses) asks the callback before the widget enters
  it; `true` means the host did the navigating itself and the widget stays
  where it is - or where the host put it from inside the callback - and
  `false`, or no callback, keeps the built-in behaviour. For a display that
  is one part of a larger one: UltraFiler's folder preview hands the step to
  the folder display beside it. A shortcut to a folder is followed without
  asking, and a file still goes to `onFileActivated`. Tested by
  `FilerFolderActivatedTest` (Linux, macOS and Windows). Doc: *A host that
  takes over an opened folder* in `UltraCanvasFilerWidget.md`.

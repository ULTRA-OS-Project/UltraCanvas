- **macOS: files dragged from the Finder can be dropped on a window.** The
  macOS layer never registered for dragged files, so no `DragEnter`,
  `DragOver`, `DragLeave` or `Drop` event was ever produced there and
  nothing could be dropped on any application - a document on UltraOffice,
  a picture on a page or a slide, files on UltraFiler. The content view
  (`UltraCanvasView`) now registers for file URLs and answers
  `NSDraggingDestination`: the window gets the same four events X11, Wayland
  and Windows deliver, `Drop` with the files' UTF-8 paths in `droppedFiles`
  (a line each in `dragData`) and the pointer in window coordinates. The
  source is told the drop is a copy. `DragOver` comes when the pointer
  moves, not on a timer while it rests. A drag that holds no file - text, a
  picture's bytes, a file promise (a picture dragged out of Safari or
  Photos) - is not taken. Dragging files out of a window is still not
  implemented on macOS.

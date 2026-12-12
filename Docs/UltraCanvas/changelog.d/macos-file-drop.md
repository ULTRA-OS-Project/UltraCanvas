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
  picture's bytes alone - is not taken.
- **macOS: promised files are taken too.** A picture dragged out of Safari
  or Photos, an attachment dragged out of Mail, is no file yet: the source
  promises to write one where the drop tells it to. The view reads the
  promises (`NSFilePromiseReceiver`), has them written into a folder of the
  drop's own in the user's temporary folder, off the main thread, and posts
  `Drop` with their paths when the last has arrived - or after 30 seconds
  with those that did, should the source never write one. A drag that
  offers real files is taken at those; the window may be closed while the
  files arrive.
- **macOS: files can be dragged out of a window** (`StartNativeFileDrag`,
  which returned `false` there). An AppKit dragging session with the
  content view as `NSDraggingSource`: the files as file URLs, the first
  eight icons piled under the pointer. The target may copy, move or link;
  `onFinished(accepted, moved)` reports what it did, so a file view rescans
  its folder after the Finder moved files out of it. UltraFiler's and the
  desktop's drags therefore reach the Finder and other applications; before,
  the drag stopped at the window's border. The content view also forgets
  its window when the window is destroyed, so a drag or a promise that ends
  later calls nothing. `StartNativeSaveDrag` (the Save dialog's file badge)
  is still not implemented on macOS.

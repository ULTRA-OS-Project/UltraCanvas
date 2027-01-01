- **UltraCanvasMediaViewer: files iCloud has not put on the device (iOS).**
  A folder's files that iCloud keeps only as a hidden `.Name.icloud`
  stand-in are in the viewer's list under their own names, so the arrow
  keys, a swipe and the slideshow reach them. The one reached is downloaded
  under the loading ring (`name · loading` in the info bar) and shown when
  it is here; one that cannot come says why. Neighbours are not fetched
  ahead, and the slideshow waits for a file on its way. `GetLoadingPath()`
  names the file while it downloads, and `onFileDownloaded` tells a host
  that lists the folder when a file has come.

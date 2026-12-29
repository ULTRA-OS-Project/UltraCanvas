- **iOS: thumbnails of iCloud files not on the device.** A thumbnail or text
  page of a file iCloud keeps as a stand-in downloads the file first, on the
  thumbnail worker, when the stand-in records at most
  `UltraCanvasFilerWidget::SetPreviewDownloadLimit` bytes (default 50 MB; 0
  downloads nothing for a preview). Only tiles on screen or in the prefetch
  band ask; a download stops when its tile scrolls away, the folder changes
  or the view closes, and that tile asks again when it is back in view. A
  bigger file, or one the provider could not deliver, keeps its type's icon
  and is not retried until the folder is read again. A folder's own icon
  never downloads the pictures it shows.

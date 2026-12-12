- **iOS: files iCloud has not put on the device open.** iCloud Drive keeps
  such a file as a hidden stand-in, `.Name.ext.icloud`. The file display
  (`UltraCanvasFilerWidget`) now lists it under its own name and size
  (`FilerEntry::notDownloaded`), and opening it - double-click, Enter, *Open
  with* the default application - fetches it first, with the busy pointer,
  then opens it; a failure (offline, signed out, five minutes without an
  answer) is reported through `onError`. `UltraCanvasFolderAccess` 1.1.0
  adds `ReadCloudPlaceholder` (the stand-in read as its file, every
  platform), `NeedsDownload` and `Download` (a coordinated read through
  `NSFileCoordinator` off the UI thread, so any File Provider delivers the
  file; elsewhere nothing to fetch). Test: `FolderAccessTest`.

- **A program updated while it runs still starts with the computer (Linux).**
  `SetLaunchAtLogin` wrote the program's path as the system names a replaced
  file, "`<path> (deleted)`", so nothing was started at the next sign-in. It
  names the path, where the update is; an entry already written that way reads
  as off, so it can be switched on again. The location service is told the
  program's right name in the same case.
- **WebP, TIFF and GIF pictures are read from the clipboard on X11.**
  `UltraCanvasClipboard::GetImage` asked for PNG, JPEG and bitmaps only, so a
  picture another program offers in one of the other three could not be pasted
  in any application. Of several formats the best is taken, PNG first.
- **On Wayland `GetImage` names a picture's format by its MIME type**
  (`image/png`, not `png`), as on every other platform.

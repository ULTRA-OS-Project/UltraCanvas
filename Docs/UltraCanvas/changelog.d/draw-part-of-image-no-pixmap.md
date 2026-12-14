- **`DrawPartOfImage` crashed on a picture it could not decode.**
  `IRenderContext::DrawPartOfImage` (`UltraCanvasRenderContext.h` 2.16.1),
  by image and by path, passed the picture's pixmap on without looking, and
  `GetPixmap` is null for a file that is gone or one whose header reads but
  whose pixels do not decode (a PNG cut short, a HEIC without its decoder).
  The profile picture's cropper and previews check the size, which such a
  file has, and then crashed the application. It now draws nothing, as
  `DrawImage` and `DrawMask` already did. `ImageUndecodableTest` draws a
  truncated PNG and a missing file through both overloads; against the old
  header it ended in a segmentation fault.

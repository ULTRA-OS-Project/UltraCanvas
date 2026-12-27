- **QRreader, a new application** (`Apps/QRreader`, `BUILD_QRREADER`): reads
  the QR code in a picture that is opened, dropped or pasted, shows where its
  link goes and opens it. In the Linux, Windows and macOS packages; left out
  of a build without zbar.
- **`QRCodeUtils::ScanQRCodePicture`: a still picture read thoroughly.** The
  scans for camera frames look once, against one threshold for the whole
  picture, and missed codes at one pixel per module, light on dark, in a pale
  print or in uneven light. The new one enlarges a small picture, brings a
  large photo down (and tries again larger), reads it against its local
  brightness and then as light on dark; QR codes only, corners in the
  picture's own pixels. Takes a `UCImage`. `ScanQRCodeFile` and
  `ScanQRCodeImage` are unchanged.
- **`UltraCanvasZoomPanImage::GetShownImageRect`**: where the picture lies in
  the element at the current zoom, for marks a subclass draws over it.
- **A dashed border goes round its rounded corners.** The four sides were
  stroked one by one along their straight parts, so every rounded drop zone
  had gaps at its corners.
- **Linux: a drop that brings no file ends the drag for the window.** A
  picture dragged out of a web page is offered as its address: the window had
  its `DragEnter` and `DragOver` and then heard nothing, so a drop highlight
  stayed lit until the next drag. It gets a `DragLeave` now, on X11 and on
  Wayland.

- **`UltraCanvasApplicationBase::onDisplayLost` (Linux, X11 and Wayland).**
  Called once before an application ends because its display server closed the
  connection, as it does at the end of a session, often before any signal to
  quit arrives: the last moment to write down what must not be lost.
  `ExitFromSignalTest` covers it on X11.
- **`UCRasterDocument::ExportUCDQuickly`** (and `UCD::Writer::SetQuick`) writes
  a layered copy of an image in about a tenth of the time `SaveUCD` takes, the
  file about a fifth larger, for a program that has to end at once.

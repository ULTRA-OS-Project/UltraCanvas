- **`UCRasterDocument::Listener::aboutToChange`** is called before a layer is
  changed, copied for undo or read by an operation. An editor that shows a
  preview in the layer's own pixels takes it out there, so it cannot get into
  the picture or the undo history. `UCRasterDocument::AboutToChange()` says it
  for a tool that writes to a layer itself.

- **`UltraCanvasClipboardHistory::MarkCopiedBack(id)`.** An entry put back
  on the clipboard from the history's own list is counted as used but keeps
  its place; the copy the recorder then sees of it is
  `ClipboardRecordResult::CopiedBack`, not `MovedToTop`. Image thumbnails
  are 128 px on their shorter side (`<hash>-2.png`); a thumbnail made
  before is rebuilt from the stored image when its entry is listed.

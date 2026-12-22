- **Filer: a file list read on a worker thread.** `UpdateFileList(entries)`
  puts entries on display that were read beforehand with the now public,
  static `StatEntryForPath(path, entry)`, without looking them up on the UI
  thread again, and keeps the scroll position, the selection and the
  thumbnails; `ShowFileList()` starts anew. `ActivateSelectedEntry()` opens
  the selected entry as a double-click does.
- **Dropdown: a button narrower than its text ends it in "…"** instead of
  clipping it in the middle of a letter - one in a toolbar that may shrink
  (`FlexShrink` with a `minWidth`), `SetFitWidthToItems` included.
- **Windows: asking for the system's recent files again is cheap.**
  `UltraCanvasFileLoader::ListSystemRecentFiles()` opened every shortcut of
  the Recent folder on every call; it now keeps what each one points at and
  reads only those written since.

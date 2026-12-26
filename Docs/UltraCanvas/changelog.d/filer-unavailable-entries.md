- **The file display can keep entries whose drive is not connected.**
  `FilerEntry::unavailable` draws an entry of a file list greyed out; opening,
  copying, renaming or deleting it calls `onUnavailableUsed` and does nothing
  else. `UltraCanvasFilerWidget::UnavailableEntry()` makes one from a path.
- **`VolumeIdOf(path)`** says which mounted volume a path is on, to tell a
  deleted file from one whose drive is away.
- **The file dialog does not wait for a network drive that is switched off.**
  Folders pinned in UltraFiler are looked up side by side, one drive each, and
  one that has not answered after 0.7 seconds is left out.

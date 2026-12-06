- **A copied, moved or renamed file keeps its thumbnail.** The filer widget's
  paste (copy and cut) and rename now take the file's thumbnails along in the
  disk cache (`ThumbnailDiskCache::CarryOver`), so the copy shows at once
  instead of being decoded again; a folder carries the files in it (at most
  5000). Only an entry drawn from the same bytes is carried - an unchanged
  source of the same size for a copy, the same size for a move - and a move
  removes the old entries. A host's own copy code can call it too.
- **A remote new folder goes into rename mode.** The filer widget starts the
  rename of a folder made with `remoteMakeDirectory` once a listing of that
  folder shows it (within 30 seconds), as a local new folder does.
- **A remote entry's `thumbnailPath` draws like that local file.** The
  thumbnail is looked up and cached under the local file, so a host that
  names the file an upload came from shows the thumbnail already cached for it.
- **A display can follow files as a host adds them.**
  `UltraCanvasFilerWidget::RevealWhenListed` scrolls an entry into view once
  the next scan lists it, and `IsEntryOnScreen` says whether an entry is in
  view. UltraFiler uses them to follow uploads to a drive as they land
  (`Tests/FilerFollowsUploadsTest.cpp`).
- **A refresh no longer closes the rename editor.** `Refresh()` while a name
  is being typed is held and runs once the rename is committed or cancelled,
  so a host refreshing on its own schedule - uploads landing, the folder
  watch, a copy finishing - no longer throws the typed name away.
  `IsRenaming()` and `FinishRename(commit)` are public.

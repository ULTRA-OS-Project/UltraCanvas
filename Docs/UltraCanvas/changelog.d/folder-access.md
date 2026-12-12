- **New `UltraCanvasFolderAccess.h`: picked folders kept across launches.**
  On iOS a folder outside an app's container is reachable only through the
  document picker, and only until the app quits. `FolderAccess::Remember`
  keeps the access `SelectFolder` was given as a security-scoped bookmark (in
  the app's user defaults), `Restore` opens every remembered folder again at
  the next start - under its new path if it was moved, forgetting one that is
  gone - and `Forget` ends it (`OS/iOS/UltraCanvasiOSFolderAccess.mm`). The
  iOS `SelectFolder` hands the picked URL over for this
  (`NoteiOSPickedFolder`). Elsewhere `Supported()` is false and nothing is
  kept. See `Docs/UltraCanvas/UltraCanvasFolderAccess.md`.

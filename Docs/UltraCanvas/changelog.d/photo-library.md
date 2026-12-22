- **New: UltraCanvasPhotoLibrary, the photos and videos of the device.** An
  app asks for access, lists what is there newest first, and has small
  pictures or the file itself handed to it, every answer on the UI thread.
  - Android reads the phone's gallery (MediaStore). Android 14's "Select
    photos" is an answer of its own, `Limited`, and asking again lets the
    user choose others; a refusal for good is told apart from one that can be
    asked about again.
  - Linux, Windows and macOS read the Pictures and Videos folders, or folders
    the app names. iOS and the browser have no backend yet.
- **Android: the build also makes the UltraAlbum app** and runs it on an
  Android 14 emulator: the permission prompt, the grid, a photo opened
  and swiped, one that arrives meanwhile, access to chosen photos only
  (`scripts/android-emulator-ultraalbum.sh`).

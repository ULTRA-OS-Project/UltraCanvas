- **FileLoader reads the system's list of recent files.**
  `UltraCanvasFileLoader::ListSystemRecentFiles(maxItems)` is
  `NotifyRecentFile`'s other direction: the files this person used lately in
  any program, newest first, as `SystemRecentFile` entries (path, last used,
  folder or file). On Windows it resolves the shortcuts of the Recent folder
  (`FOLDERID_Recent`) through the shell, without looking for their targets;
  on Linux it reads `recently-used.xbel` under `$XDG_DATA_HOME` with GLib's
  bookmark-file parser, leaving out what is not a local file or was marked
  private; on macOS it asks Spotlight for everything with a "last used" date
  in the last 90 days. Android, iOS and the browser have no such list and
  answer with none. The call blocks and uses nothing of the window system,
  so it is made on a worker thread. UltraFiler's History view is its first
  user (`Docs/Modules/FileLoader/README.md`, *The System's Recent Files*).

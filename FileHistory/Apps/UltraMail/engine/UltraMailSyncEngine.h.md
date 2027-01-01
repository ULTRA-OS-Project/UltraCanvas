# Apps/UltraMail/engine/UltraMailSyncEngine.h

- **0.9.0** a folder's refresh brings the bodies of the newest messages only (kBodiesWithCheck); DownloadHistory brings the others, in portions, so checks for new mail run beside it; SyncStats::foldersAdded, bodiesLeft
- **0.8.0** CacheDirectoryOf: a trailing '.' or space, a Windows device name and the characters that make two spellings of a name for macOS are escapes too (~t ~n ~z ~x, the last from the UCD's NFC quick check); .layout-4
- **0.7.0** CacheDirectoryOf escapes '_', '\', ':' and the characters Windows refuses, so "a/b" and "a_b" no longer share a directory; MigrateBodyCache moves both earlier layouts
- **0.6.0** CacheDirectoryOf / FolderOfCacheDirectory / MigrateBodyCache: folders whose names differ only in case no longer share a body directory on Windows and macOS
- **0.5.0** CreateFolder / DeleteFolder
- **0.4.0** RescanStaleVerdicts (verdicts of older rules scanned again)
- **0.3.0** SyncFolders: the server's separator kept, folders it no longer lists dropped
- **0.2.0** RefreshFolder: new mail, the reconcile with the server's list, and the mail an incremental fetch can no longer reach (skipped by an interrupted sync, stored blank, or below a stale highest UID); a cache whose UIDs the mailbox has not handed out yet (UIDNEXT) is dropped like a UIDVALIDITY change
- **0.1.0** (Phase 2)

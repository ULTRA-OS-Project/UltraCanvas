# Apps/UltraMail/engine/UltraMailSyncEngine.cpp

- **0.11.0** every text goes through Tr
- **0.10.0** RefreshFolder downloads the bodies of the newest messages only; DownloadHistory the others; SyncFolders counts the new folders
- **0.9.0** a body directory every file system takes as one name of its own: a trailing '.' or space ~t / ~n, a Windows device name (CON, NUL, COM1, ...) marked ~z, and the characters that keep a name from being in Unicode NFC - the NFC quick check's No and Maybe and every combining character, generated from the UCD (UltraMailNfcEscapeTable.h) - ~x and their code, so no two spellings of a name meet on macOS; MigrateBodyCache moves all three earlier layouts (.layout-4)
- **0.8.0** a body directory names its folder unambiguously: '/' is '_' as before, and a literal '_', '\' and ':' - which were '_' too ("a/b" and "a_b" shared one directory) - and the characters Windows refuses in a name (* ? " < > |) are '~' escapes (CacheDirectoryOf); MigrateBodyCache moves both earlier layouts (.layout-3)
- **0.7.0** collision-free body directories: a folder whose name is not in title case ("work", "WORK") is cached under its name and a ~<case mask> suffix (CacheDirectoryOf), so case twins no longer share - and overwrite - one directory on Windows and macOS; MigrateBodyCache moves an earlier version's directories once
- **0.6.1** SyncFolders stores the server's inbox as INBOX whatever it is listed as ("Inbox", a JMAP mailbox of role inbox): the mail is synced under INBOX, and the account bar counts the folder with the inbox role - which was a second, empty folder
- **0.6.0** message files read and written through UltraMailStorage (sealed at rest)
- **0.5.1** the envelope date parses an ISO 8601 UTCDate (JMAP's receivedAt) as well as an RFC 2822 Date header (IMAP)
- **0.5.0** CreateFolder / DeleteFolder
- **0.4.0** the verified sender domain is stored with the verdict; RescanStaleVerdicts after each sync of a folder
- **0.3.0** SyncFolders keeps the server's separator and drops the folders the server no longer lists
- **0.2.0** RefreshFolder / FetchMissing; the UIDNEXT check on the cache
- **0.1.1** envelope subject/from/to are RFC 2047 decoded when stored

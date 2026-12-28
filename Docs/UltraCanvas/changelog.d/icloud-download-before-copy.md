- **iOS: a file iCloud has not put on the device is fetched before Open with
  and before a copy.** *Open with* another application (one the system
  lists, an `AddOpenWithApp` entry, *Other application…*) fetches every
  selected file that is not here, side by side, and hands them over once the
  last has arrived (`UltraCanvasFilerWidget::FetchEntriesThen`); such a file
  no longer switches the submenu's applications off. Copy, paste, a drop and
  a move fetch on the operation's worker: the file chosen - which was
  skipped without a word - and every file inside a chosen folder, whose
  hidden stand-in (`.Name.icloud`) is copied as the file it stands for
  instead of as itself. The progress window names the file being fetched,
  its Cancel stops the wait, and the count before a copy takes a stand-in at
  its file's size. `UltraCanvasFolderAccess` 1.2.0 adds `DownloadNow` (the
  coordinated read waited for on a worker, stopped by Cancel or after five
  minutes) and `CloudPlaceholderPath`; `Download` is built on `DownloadNow`,
  and its reasons are in the user's language. A folder's entries are now
  read before they are copied, on every platform, so a copy that changes the
  folder as it goes does not change what it copies.

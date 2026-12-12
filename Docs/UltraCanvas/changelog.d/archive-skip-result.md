- **VirtualFS: an archive entry that cannot be passed over ends the walk.**
  The libarchive provider skipped the entries it was not after without
  looking at the answer, and asked a truncated or damaged archive for the
  next entry all the same. Every such place now stops there: the listing
  keeps what it has, the archive still opens, and `GetLastError` says that
  the listing ends early; `ReadFile`, `ExtractFile`, `ExtractAll` and the
  rewrite that deletes entries answer `ReadError`. `VirtualFSTruncatedArchiveTest`
  holds it on a ZIP cut inside an entry.

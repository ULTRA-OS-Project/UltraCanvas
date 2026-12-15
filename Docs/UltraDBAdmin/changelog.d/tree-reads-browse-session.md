- **The tree and opening a table no longer wait for imports.** The tree's
  schemas and tables, and a table's description when it opens, are read on
  Browse's session through UltraDatabase's workers (`UltraDb_RunAsync`)
  instead of the window's job queue, so a long import, an export or a
  commit on the connection no longer holds up expanding the tree. The SQL
  log names them *Browse*.
- **A SQLite file locked by the window's own write is waited for.** A
  transaction large enough to lock the whole file - a big import - holds
  reads on other sessions off past their five seconds. A read of the tree,
  of a Browse page or count, or of a table's description answered *busy*
  then waits for the window's job queue to run that write and is asked once
  more in Browse's line, instead of showing "database is locked". That
  second try is cancelled like the first - another page, filter or table
  asked for - and not made at all when something else was asked for
  meanwhile; a read waiting for the lock stops at once when cancelled, so
  clicking Next through a locked file never waits out a page no longer
  wanted.
- **Search, the SQL tab, Relations and Routines say MongoDB has nothing for
  them.** Picking a MongoDB connection, or one of its databases, left
  Search, Relations and Routines on, and they sent SQL-shaped catalog calls
  to the document driver. All four now say up front that MongoDB keeps
  documents, not tables, and runs no SQL (the Documents tab's filter finds
  documents there): *Search*, *Run*, *Explain*, *Import*, *Refresh*, *New*,
  *Edit in SQL* and *Drop* stay off, Enter or Ctrl+Enter runs nothing, and
  what Relations or Routines showed of another connection goes.

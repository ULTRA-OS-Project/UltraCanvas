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
  then is asked once more behind that write and shows when the write is
  done, instead of "database is locked".
- **Search and the SQL tab say MongoDB has nothing for them.** Picking a
  MongoDB connection, or one of its databases, left Search on, and a search
  sent SQL-shaped catalog calls to the document driver. Both tabs now say
  up front that MongoDB keeps documents, not tables, and runs no SQL (the
  Documents tab's filter finds documents there); *Search*, *Run*,
  *Explain* and *Import* stay off, and Enter or Ctrl+Enter runs nothing.

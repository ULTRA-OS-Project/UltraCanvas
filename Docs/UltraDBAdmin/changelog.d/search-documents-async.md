- **Search's Stop stops the table being searched.** A search runs its
  tables one query each on UltraDatabase's workers (`UltraDb_RunAsync`), on
  a session of its own that is opened when the search starts and closed when
  it ends (the SQL log names it *Search*). *Stop* cancels the query running
  now instead of waiting for it to finish - a large table or a slow view is
  stopped at once, and the hits of the tables already searched stay. A
  Browse page or the tree no longer waits for a search.
- **MongoDB: the Documents tab reads its pages through
  `UltraDb_DocFindAsync` and `UltraDb_DocCountAsync`.** Pages and counts
  are answered in the order asked, on a session apart from the tab's writes
  (Browse's, or the other database's own). A page or a count no longer
  wanted - another page, filter or collection asked for meanwhile - is
  stopped on the server, never a save or an import running beside it.
  *Prev*, *Next* and *Find* work while a page is read.
- **The Documents tab keeps working after its connection is refreshed.**
  Refreshing or editing a MongoDB connection closed the sessions of its
  other databases, and a collection of one of them then answered
  "connection not found"; the tab registers them again before it reads or
  writes.

- **Browse reads its pages on a session of its own, and drops the ones no
  longer wanted.** A page and the row count run on UltraDatabase's workers
  (`UltraDb_RunAsync`) instead of the window's job queue, one after another
  in the order asked, on a third session per connection (the SQL log names
  it *Browse*). A page asked for while another waits or runs takes its
  place - the older one never starts, or is stopped on the database - so
  clicking quickly through a slow table runs only the page last asked for,
  and a new filter does the same to the count. A page no longer queues behind
  a search, an export or a commit, and is never read inside the window's
  transactions; picking another table or closing the tab stops both. *Prev*
  and *Next* work while a page is read. A relay connection the page uses
  now opens up to four of a user's relay sessions - the window's, Browse's,
  the console's and, while a search runs, Search's (`sessions_per_user`, 16
  unless set).

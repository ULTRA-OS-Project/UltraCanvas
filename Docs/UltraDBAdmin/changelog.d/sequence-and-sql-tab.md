- **A SQL Server sequence opens.** A click on one in the tree said "Invalid
  object name", as SQL Server refuses `SELECT * FROM` a sequence. Browse now
  shows where it is, its bounds, its step, its cache and its type, from
  `sys.sequences`.
- **The SQL tab keeps its connection when the selected table is renamed.** It
  went on saying *Runs on ...* while **Run** asked for a connection, and
  likewise after the selected table was dropped, or its schema read again for
  another reason. The table's schema is now what is selected. A rename in
  Structure no longer takes the tree away from another connection picked
  before **Apply**.

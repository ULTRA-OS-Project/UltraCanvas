- **The message list no longer jumps back to the selected message.** Every
  mail check updates the rows in place, and each time it scrolled the list
  until the selected message was in view again - so reading further down the
  list than the message last clicked was interrupted every few minutes. The
  list now stays where it was scrolled to: the rows in view stay in view,
  whatever arrived or was deleted above them (mail streaming in during a sync
  included). At the top it stays at the top, where new mail shows.
- **Several messages can be selected and acted on together.** Ctrl+click adds
  a message to the selection or takes it out, Shift+click and Shift with the
  arrow keys select a range, Ctrl+A selects everything; the list's title says
  how many are selected. Selecting several opens none of them and marks none
  read. The right-click menu on a selection marks them read or unread, marks
  them as spam (or not spam), moves them to a folder or deletes them - over
  one connection, with one refresh of the list at the end.
- **Delete in the message list's menu, and the Delete key.** The row menu has
  a *Delete* entry, and the Delete key deletes what is selected in the list,
  one message or many: to the Trash folder where the account has one. Without
  a trash (or inside it), deleting several at once asks first, because they
  are then gone for good. A message deleted, moved or marked as spam from the
  list or the reading pane hands the selection to the message after it, so
  the Delete key works its way down the list; before, the pane was left
  empty and nothing was selected.
- **A filter panel beside the search field.** The funnel button opens a panel
  with a sender or recipient address, a subject and a span of days (from a
  date, to a date, both included; either may be left open). The conditions
  apply together and on top of the search field and the *Show emails* kind,
  *Clear* takes them off, and the funnel stays lit - and the title says
  "filtered" - for as long as one narrows the list. Needs the list view of
  the framework change `listview-multi-selection-keys`.

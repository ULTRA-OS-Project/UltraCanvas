- **The search field finds words in the text of the messages.** It looked in
  the sender and the subject only. Now every word typed may also occur in the
  message itself - the body as it reads (an HTML body without its markup) and
  the names of the attachments - for the messages already downloaded to this
  computer; nothing is fetched for a search. The first search in a folder
  reads its bodies in the background: matches by sender and subject show at
  once, the rest as the text arrives, and the list's title says "searching
  the message text…" until it is done. The text is held in memory for that
  folder only and never written to disk. Needs `utf8_lower` of the framework
  change `utf8-lower`.
- **The dates in the message list and the reading pane are in local time.**
  They were formatted in UTC while "today" was counted from local midnight,
  so a message from late last evening could show a bare time of day as if it
  were today's (east of Greenwich), today's early mail a date (west of it),
  and every time was off by the zone's offset.
- **The message list's remaining English-only texts are translatable.** The
  *Show emails* choices, "Needs an answer" / "Doesn't need an answer", "Block
  / Unblock everything from …", "Back to list", "(no subject)", the badge
  column's tooltip, the folder tree's "Inbox" and the list title's "N
  messages, N unread" and filter name went straight to the screen; they go
  through `Tr` / `TrF` / `TrN` now.

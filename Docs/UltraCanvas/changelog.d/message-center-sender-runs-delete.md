- **`UltraCanvasMessageCenter` 0.4.0: one sender's messages under one name,
  Delete and a right-click menu, and the list stays where it is.** Messages
  that follow one another from the same sender (same section, conversation
  or application, and sender) stand under one heading: each row under it is
  short, its text only (`IsContinuationRow`), until another sender comes.
  Delete dismisses the selected row and selects the next; the right-click
  menu offers *Dismiss* and *Dismiss all from <sender> (<n>)*
  (`DismissFromSameSender`), read *Delete* with
  `SetKeepRowsDismissedElsewhere`. Rebuilding the rows (a row read, one
  arriving or going) no longer scrolls the list back to the top. A message
  without an icon that names its application (`MessageCenterEntry::appId`,
  which the chat and mail mirrors now carry) shows that application's icon
  instead of its initial.
- **`UltraCanvasDesktopShell::FindApplicationIcon(appId, size)`**: the icon
  of an application known only by its id - on Windows the AppUserModelID's
  icon through `shell:AppsFolder`, as the Start menu shows it; elsewhere
  `FindDesktopIconFile`.

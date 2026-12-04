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
- **`UltraCanvasMessageCenter`: the detail reads as a mail; Open always does
  something; the real unread count; icons.** The detail pane's heading
  (`MessageCenterEntry::heading`: a notification's summary, a mail's
  subject, a chat's sender and conversation) wraps whole instead of being
  cut off, and the text below it - no longer repeating the heading
  (`DetailText`) - stands on a white page of its own: a display-only
  `UltraCanvasTextArea`, selectable and scrolled. The meta line no longer
  spells out an application's id. *Open* without an `onOpen` and without an
  action brings the notification's application in front, or starts it
  (`OpenDefault`; a Windows notification read through the listener has no
  actions, so *Open* did nothing); `CanOpen` hides the button where nothing
  can be opened. The unread badge shows the number as it is (no *99+*) at
  the size of the sections' text. *Open*, *Mark read / unread*, *Dismiss* and
  *Refresh* carry icons, and the right-click menu offers *Open* and *Mark
  read / unread* too, each with its icon. `SetKeepRowsDismissedElsewhere`
  labels the button *Delete* itself, from the standard set.
- **`UltraCanvasDesktopShell::OpenApplication(appId, &error)`**: an
  application known only by its id in front - its open window activated,
  else started (Windows: by its AppUserModelID through `shell:AppsFolder`).

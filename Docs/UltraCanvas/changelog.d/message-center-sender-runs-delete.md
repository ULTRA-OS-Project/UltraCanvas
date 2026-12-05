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
  can be opened. *Open*, *Mark read / unread*, *Dismiss* and
  *Refresh* carry icons, and the right-click menu offers *Open* and *Mark
  read / unread* too, each with its icon. `SetKeepRowsDismissedElsewhere`
  labels the button *Delete* itself, from the standard set.
- **`UltraCanvasDesktopShell::OpenApplication(appId, &error)`**: an
  application known only by its id in front - its open window activated,
  else started (Windows: by its AppUserModelID through `shell:AppsFolder`).
- **`UltraCanvasMessageCenter` 0.4.1: macOS-like chrome.** The detail's
  *Open*, *Mark read / unread* and *Delete* are icon buttons of one size
  beside the heading (Ghost, each with its tooltip); a notification's own
  actions stay as text buttons of one width below the text. A status bar
  along the bottom (`GetFooter()`, where an application adds its own
  controls) counts the messages and the unread ones, and shows the bus as a
  green or red dot with *Connected* / *Not connected* (the details in its
  tooltip). Each row is one column the delegate lays out across the list's
  width - the time right-aligned on the first line - so the time is no
  longer cut off under the scroll bar and no horizontal scroll bar appears.
  The list's and the text's scroll bars are slim (8 px, rounded, hidden at
  rest). The search field shows a magnifier. The section tabs carry each
  section's message count as a chip (none on an empty section), in place of
  the separate unread badge.
- **`UltraCanvasTextInput` 1.16.0: `SetLeadingIcon(path, size)`** - an icon
  inside the field before the text (a search field's magnifier), drawn in the
  placeholder's colour; the text, caret and selection start after it.
- **`UltraCanvasSegmentedControl` 1.9.0: `SetSegmentBadge(index, text)`** - a
  chip after a segment's caption (a count), a faint pill in the segment's
  text colour that reads on the selected segment as on the others; the
  segment widens by it. In `SegmentWidthMode::Equal` the control now
  measures as wide as its widest segment times their number, so the widest
  caption is no longer shortened.

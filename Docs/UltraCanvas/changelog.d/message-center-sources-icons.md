- **UltraCanvasMessageCenter 0.3.0.**
  - Each row starts with its application's icon (`MessageCenterEntry::icon`:
    a file, a `file://` URI or an icon-theme name, from the notification's
    `icon` or a mirror's), else the application's initial on a disc.
  - The sources tree shows only the chosen section (all three under *All*),
    and groups the chats under their messenger
    (`MessageCenterEntry::serviceTitle`: *WhatsApp*, *LINE*, *Telegram*);
    selecting a messenger shows its chats (`SetSourceService`). The tree is
    rebuilt in place, so it keeps its scroll position and repaints its
    counts when a row is read, and takes the list's thin, rounded
    scrollbar.
  - `SetKeepRowsDismissedElsewhere(true)`: a row goes only by *Dismiss* (or
    `RemoveEntry`) - not with a `system.notification.dismissed` or
    `feed.dismissed` from elsewhere, and not when a *Refresh* no longer
    finds it in the journal. `GetDismissButton()` lets a host name that
    button.
- **UltraMessage notification adapters.**
  - LINE is a messenger (`GuessAppKind`: Windows' `NAVER.LINEWIN8` package,
    macOS' `jp.naver.line`, an application named *LINE*), so its
    notifications get a chat mirror.
  - A chat or mail mirror carries the notification's `icon`.
  - Windows' notification listener saves each application's logo (the
    Start menu's, `AppDisplayInfo::GetLogo`) once under
    `<local data>/UltraMessage/icons` and gives it as the notification's
    `icon`.
- **Windows: the caption buttons' tooltip no longer stays on the screen.**
  A window hidden or closed while Windows showed its "Maximise" (or
  "Close") tooltip - UltraNotifications' Close, which only hides the window
  while it runs in the background - left the tooltip standing until the
  pointer passed over it. Hiding or destroying a window now takes the
  system's caption tooltip down with it.

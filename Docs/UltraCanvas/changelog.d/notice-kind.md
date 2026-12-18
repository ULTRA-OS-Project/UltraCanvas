- **A desktop notice says what its count is.** `PublishNotice` takes a
  `DesktopNoticeKind`: `OwnCount` (the default) for the publisher's own
  unread items, `TotalOfOthers` for a total of other programs' counts. The
  desktop puts only an own count on the publisher's taskbar button, so a
  program that adds up other programs' numbers needs no special case in the
  desktop. Notices written before read as `OwnCount`.
- **A test for the launcher counts on a private bus.** `LauncherCountsTest`
  runs `UltraCanvasLauncherCounts` and `SetBadgeCount`'s signal under
  `dbus-run-session` on Linux: counts arrive, are hidden, read in every
  integer type and dropped when their sender leaves the bus, and `Stop`
  ends the listener with no callback after it, also twice and on restart.

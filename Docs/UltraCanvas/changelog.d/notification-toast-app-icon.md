- **A notification toast shows the icon of the application that sent it.**
  `UltraCanvasNotificationToast` drew an icon only when the notification
  named an image file, so most toasts on the ULTRA OS desktop - a
  freedesktop notification names an icon-theme name, a Windows one or a
  tray balloon none at all - had the application's name alone. The icon the
  notification names is now looked up when it is an icon-theme name (and a
  `file://` URI is decoded), and a notification that names none shows its
  application's own icon (`UltraCanvasDesktopShell::FindApplicationIcon` by
  its `appId`, the bus sender, then its name), as UltraNotifications' list
  already did. The icon is 18 px; `NotificationToastContent::appId` is new.
  Covered by `Tests/UltraMessage/test_toasts.cpp`; see *Notes* in
  `Docs/UltraCanvas/UltraCanvasNotificationToast.md`.

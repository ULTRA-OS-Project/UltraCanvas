- **UltraMessage: a notification names its application's icon apart from
  its picture** (`SystemNotification::appIcon`, `appIcon` on the bus). On
  Windows the toasts are headed with it: the AppUserModelID was registered
  with the picture of the first notification, so ChatCube's toasts were
  headed with the portrait of the first person who wrote. A balloon whose
  picture it cannot draw (a JPEG portrait) shows the application's icon
  instead of the broker host's.

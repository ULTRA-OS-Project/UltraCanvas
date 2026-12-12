- **Notification toasts have a dark look, and the stripe says what kind of
  news it is.** `UltraCanvasNotificationToast` had one light style for every
  notification, drawn light also beside a dark desktop's bars, and its stripe
  was the accent colour for everything but a critical one.
  `NotificationToastStyle::Dark()` is the second stock style beside
  `Light()`, a style now holds the action and close buttons' colours too, and
  `UltraCanvasNotificationToastHost::SetStyle` restyles the toasts already
  on screen. The stripe is grey for a low-priority notification
  (`lowAccent`), the accent for an ordinary one, amber for a warning
  (`warningAccent`) and red for a critical one or an error - a warning or an
  error being a category whose last part says so (`device.warning`,
  freedesktop's `device.error`), read into `NotificationToastContent::tone`.
- **A toast can be kept until closed.**
  `UltraCanvasNotificationToastHost::Keep(id)` holds a toast until it is
  closed, acted on or withdrawn, whatever its urgency - for a warning that
  must not be missed and is not critical.

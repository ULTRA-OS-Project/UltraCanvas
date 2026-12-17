- **Windows: the number on a taskbar button is larger, and counts up to
  99.** `SetBadgeCount` drew small digits in a red disc and showed 9+ for
  any count above nine. Now the digits are as large as the badge allows:
  one digit on a disc, two on a rounded square that uses the full width.
  Counts up to 99 show as the number, and anything above 99 shows a plus.
  Screen readers still get the exact count.
  - The badge is still an overlay icon (`ITaskbarList3::SetOverlayIcon`).
    Windows draws it at small-icon size at the button's lower right, which
    is as large as a desktop program can make it. The larger badge at the
    top right that packaged apps such as WhatsApp and Teams show needs a
    package identity.

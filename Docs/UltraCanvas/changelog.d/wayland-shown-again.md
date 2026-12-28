- **Wayland: a window shown again after `Hide()` keeps its name.** The
  compositor forgets a window's title, application id and size limits when it
  is hidden; the window now says them again, so a program that goes to the
  background and comes back is no nameless entry on a taskbar.

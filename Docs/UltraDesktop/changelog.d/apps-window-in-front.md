- **The Apps window opens in front, and comes back when asked for again.**
  On Windows it could open behind the desktop - from the Win key, or after
  it had been closed once - and the Apps button then seemed to do nothing.
  It was shown without being raised or activated (the desktop's panels do
  both), and Windows leaves a window shown by a program it does not count
  as the foreground one where it was put. It is now raised and activated as
  it opens (`UltraDesktopAppStarter::Open`), and the Apps button or the Win
  key on an open one - minimised or under other windows - brings it back
  with the filter box ready to type in. A window the system destroyed
  without closing it no longer counts as open, so the next Apps opens a new
  one.

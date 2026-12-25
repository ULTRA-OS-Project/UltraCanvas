- **X11: windows no longer freeze while a screen saver window is up.** The
  framework asked the X server for a backing store for every window, and the
  server does not bring that copy to the screen while any program's saver
  window - a screen locker's, for one - is up. Each window now has a picture
  of its own on the server instead, as on the other platforms: frames are put
  together in it and copied to the window, and a part that comes to light is
  copied from it without anything being drawn again.
- **UltraCanvasSystemPower: a screen saver timeout above 9 hours is put
  back.** On X11, where the server had been started with such a one, serving
  the idle inhibition ended the program with an X error; one above 18 hours
  came back as a far shorter one.
- **Test `WindowExposeTest`:** what the screen shows of a window after another
  program's window, a menu or a tooltip was in front of it, and while a screen
  saver window is up.

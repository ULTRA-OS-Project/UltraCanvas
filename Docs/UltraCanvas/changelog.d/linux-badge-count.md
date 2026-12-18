- **`SetBadgeCount` works on Linux.** On X11 and on Wayland the number now
  goes on the application's icon in the panel or dock: the window sends
  `com.canonical.Unity.LauncherEntry.Update` on the session bus (the Unity
  launcher API that KDE Plasma, the GNOME Dash to Dock / Ubuntu Dock, Plank
  and Latte show), naming the application by its desktop entry - the one
  named after the application, else the one whose `StartupWMClass=` is its
  name, `$FLATPAK_ID.desktop` in a Flatpak
  (`OS/Linux/UltraCanvasLinuxLauncherEntry.cpp`). Without a session bus it
  does nothing. Before, the call did nothing on Linux.

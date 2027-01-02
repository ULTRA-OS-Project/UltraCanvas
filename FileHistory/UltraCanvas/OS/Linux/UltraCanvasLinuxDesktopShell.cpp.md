# UltraCanvas/OS/Linux/UltraCanvasLinuxDesktopShell.cpp

- **1.10.1** (2027-01-02) CaptureScreenArea with the mouse pointer (XFixesGetCursorImage), where the build and the server have XFixes
- **1.10.0** (2026-12-29) a tap of the Super key under a window manager that holds the Super key itself (GNOME, Cinnamon, Xfce): XInput 2.2 is asked for, whose raw events come during another client's grab. With 2.0 Super+Space counted as the tap and the tap did not; Super+click is no tap either. Keys by the names KeyShortcut writes ("Space", "PageUp", ";")
- **1.9.0** ListScreens says how large a monitor is: its EDID, else RandR's millimetres
- **1.8.0** ListScreens says what a monitor is called (its EDID, a property of the RandR output) and whether it is the computer's own panel
- **1.7.1** ListScreens gives each monitor its RandR name
- **1.7.0** GetPointerPosition (XQueryPointer on the root window)
- **1.6.3** CaptureWindowImage: the window's rectangle of the screen
- **1.6.2** KillProcess moved to UltraCanvasLinuxDesktopShellSession.cpp, shared with the Wayland backend
- **1.6.1** the procfs and sysfs probes moved to UltraCanvasLinuxDeviceProbes.cpp, shared with the Wayland backend
- **1.6.0** CaptureScreenArea: one rectangle of the root window (XGetImage of that much, not the whole screen and a crop)
- **1.2.1** ReserveScreenEdges reserves only the root's edges the window lies on, its strips the window's own extent: a desktop on one monitor of several claims nothing on the others
- **1.2.0** "Super" alone, a tap of the Super key, watched through XInput2's raw key events (no grab, so every Super+X combination still reaches its owner); the end of the session, the lock and the loudspeaker moved to files of their own (UltraCanvasLinuxDesktopShellSession.cpp, UltraCanvasLinuxDesktopShellAudio.cpp); the notification area to UltraCanvasLinuxTrayHost.cpp (StatusNotifierWatcher and host over D-Bus), with the pointer's position shared through UltraCanvasLinuxDesktopShellInternal.h
- **1.1.5** a held shortcut counts once on a server without detectable auto-repeat: the release before each repeat is dropped
- **1.1.4** ListScreens (RandR monitors); the wake pipes no longer block: draining one after the wake hung Stop() for good
- **1.1.3** DesktopReplacement, EndSession and the tray host (none of them here: the session owns the desktop, the sign-out and the tray, which on X11 is a protocol of its own)
- **1.1.2** ListNativeApplications (none: desktop entries are the list); ReplaceSystemDesktop (none: the session starts the desktop)

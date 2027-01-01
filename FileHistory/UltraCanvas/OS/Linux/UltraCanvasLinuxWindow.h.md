# UltraCanvas/OS/Linux/UltraCanvasLinuxWindow.h

- **1.9.0** (2026-12-25) the window's picture is a pixmap of its own, copied to the window (picture, CopyPictureToWindow), instead of the X server's backing store
- **1.8.0** SetBadgeCount: the number on the application's icon in the panel or dock (the Unity launcher API, UltraCanvasLinuxLauncherEntry.h)
- **1.7.0** RequestAttention (the urgency hint and _NET_WM_STATE_DEMANDS_ATTENTION)
- **1.6.0** GetWindowPosition is the frame's corner, GetContentScreenOrigin the content's; RefreshConfigPosition keeps config_.x / config_.y with the window
- **1.5.1** TellMoveWithResize: onWindowMove hears a move (ConfigureNotify)
- **1.5.0** SetAlwaysOnTop (_NET_WM_STATE_ABOVE while the window lives)
- **1.4.0** IsOnCurrentDesktop / MoveToCurrentDesktop (_NET_WM_DESKTOP)
- **1.3.0** a destructor, which releases the native half
- **1.2.0** SetNativeWindowShape
- **1.1.0** per-monitor HiDPI (deviceScale) support

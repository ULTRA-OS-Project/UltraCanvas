# Apps/ChatCube/ui/ChatCubeAlerts.cpp

- **0.3.0** (2026-12-27) NotifyCall: a call's notification, with Accept and Decline (onAction); the chime moved to ChatCubeSounds
- **0.2.2** the chime plays on a thread of its own (ChimeLoop): the sound device's answers no longer hold up the window
- **0.2.1** the notification names ChatCube's own icon apart (appIcon): Windows heads its toasts with it, and a balloon that cannot draw the portrait (a JPEG) shows it, not the icon of the program hosting the broker (UltraDesktop's)
- **0.2.0** the toast activator: a click on a Windows notification after the broker's host has quit (or ChatCube itself) still opens the chat, from the notification's launch
- **0.1.0**

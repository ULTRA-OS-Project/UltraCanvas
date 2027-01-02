# UltraCanvas/include/UltraCanvasDesktopShellBackend.h

- **1.18.1** (2027-01-02) CaptureScreenArea's withPointer, CanCapturePointer, DrawPointerImage; the microphones' and the cameras' switches
- **1.18.0** (2026-12-29) AudioOutputHints, DescribeAudioOutput: a headset or a loudspeaker, by Bluetooth or not
- **1.17.0** MonitorSizeFromEdid, SetMonitorSize
- **1.16.0** MonitorModelFromEdid, MonitorModelFromMakeAndModel, IsBuiltInConnection
- **1.15.0** ULTRACANVAS_LAUNCHER_COUNTS_NATIVE (UltraCanvasLauncherCounts on Linux/BSD)
- **1.14.0** macOS: GetScreenSize, ListScreens and GetPointerPosition native (ULTRACANVAS_DESKTOPSHELL_NATIVE_SCREENS)
- **1.14.0** SystemDesktopSwitchUnavailableReason(how)
- **1.13.0** GetPointerPosition
- **1.12.0** EmbeddedHost: an in-program window manager answers where no native backend does (Android's desktop mode)
- **1.11.0** macOS: the screen's capture native (ULTRACANVAS_DESKTOPSHELL_NATIVE_CAPTURE)
- **1.10.0** CanOpenDisplaySettings, OpenDisplaySettings
- **1.9.0** CaptureWindowImage
- **1.8.0** macOS: ListNativeApplications and LaunchShortcut native (ULTRACANVAS_DESKTOPSHELL_NATIVE_APPLICATIONS)
- **1.7.0** GetWindowBounds, MoveWindowTo, KillProcess
- **1.6.0** LockSession; the loudspeaker's volume; TrayHostMenuActivate
- **1.5.0** LaunchPackagedApplication (Microsoft Store applications), ListScreens
- **1.4.0** DesktopReplacement::Instead, the tray host, EndSession
- **1.3.0** the Windows backend; ListNativeApplications; in place of the system's desktop

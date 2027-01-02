# UltraCanvas/OS/MSWindows/UltraCanvasWindowsApplication.cpp

- **1.14.1** (2027-01-02) WM_ENDSESSION: onApplicationExitRequest before Windows ends the process, and a RequestExit for an installer
- **1.14.0** (2026-12-13) a MouseMove carries the buttons held (UCEvent::heldButtons, from MK_*)
- **1.13.0** a wheel event carries the travel WM_MOUSEWHEEL / WM_MOUSEHWHEEL measured (UCEvent::wheelNotches: the delta over WHEEL_DELTA, a fraction for a touchpad)
- **1.12.0** the destructor destroys the windows first, while the native application still stands
- **1.11.1** the start's log line counts the fonts read from the Windows font folder
- **1.11.0** the Windows font folders by path (GenerateWindowsFontFoldersConfig), added to a font set that does not read them, and a log line saying whether it does
- **1.10.0** RegisterPlatformBundledFonts: the start's font set-up (system font folders, aliases, bundled fonts, FC font map), shared with a tool
- **1.9.0** the system fonts are the desktop's (UltraCanvasWindowsSystemFont.cpp), not Ubuntu 12
- **1.8.0** the exit watchdog is armed when the main loop has ended
- **1.7.1** the inline config for an empty fontconfig scales bitmap fonts (GenerateBitmapScalingConfig): colour emoji at the text's size
- **1.7.0** the inline config for an empty fontconfig carries the generic aliases (GenerateFontAliasConfig), and the emoji setting is applied (ApplyEmojiSettings)
- **1.6.0** every thread's Pango font map reads fontconfig (PANGOCAIRO_BACKEND=fc once the main thread's FC map exists), and the start's symbol fonts include Cambria Math for the mathematical symbols
- **1.5.0** the system fonts are not waited for: with a cold font cache the start goes on with the bundled fonts and Windows' symbol fonts
- **1.4.0** Wheel delta normalized to +/-1 per notch

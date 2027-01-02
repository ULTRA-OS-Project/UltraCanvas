# UltraCanvas/OS/Linux/UltraCanvasLinuxApplication.cpp

- **1.15.3** (2027-01-02) the X server gone: onDisplayLost before the process ends (XIOErrorHandler)
- **1.15.2** (2027-01-02) a signal's exit request wakes the waiting loop (SetSignalWakeDescriptor)
- **1.15.1** (2026-12-29) virtualKey of a letter key under a first layout without Latin letters ("ru,us"): the letter another layout has on it, so Ctrl+C is Ctrl+C
- **1.15.0** a MouseMove carries the buttons held (UCEvent::heldButtons, from the state)
- **1.14.1** a window that appeared (MapNotify) or that the window manager has framed (_NET_FRAME_EXTENTS) takes its position into its config: where it appeared is no move, and the frame's corner is not the content's
- **1.14.0** the destructor destroys the windows first, while the display still stands
- **1.13.0** the desktop's look (DetectHostAppearanceNative): XSETTINGS fetched and its manager's PropertyNotify heard, the config folders watched
- **1.12.0** the system fonts are the desktop's (UltraCanvasLinuxSystemFont.cpp), not Ubuntu 12
- **1.11.0** the fonts and the keysym table shared with the Wayland backend (UltraCanvasLinuxFonts, UltraCanvasLinuxKeys)
- **1.10.0** a held key is one press, its repeats, and one release: detectable auto-repeat, and the fake releases dropped where the server lacks it
- **1.9.0** Property events of a clipboard copy sent in pieces go to the clipboard

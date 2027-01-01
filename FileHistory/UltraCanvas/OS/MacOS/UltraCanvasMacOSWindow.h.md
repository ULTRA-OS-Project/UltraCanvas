# UltraCanvas/OS/MacOS/UltraCanvasMacOSWindow.h

- **2.9.0** (2026-12-12) RequestAttention (the Dock icon bounces) and SetBadgeCount (the Dock's badge)
- **2.8.0** SetAlwaysOnTop: the floating level or the normal one, while the window lives
- **2.7.0** a destructor, which releases the native half
- **2.6.0** SetTransientParent: a dialog is a child window of its parent's NSWindow while both are shown (AttachToParentWindow / DetachFromParentWindow)
- **2.5.0** GetWindowPosition and GetContentScreenOrigin: top-left screen coordinates
- **2.4.0** Input method composition: the content view is an NSTextInputClient, and an element that draws compositions gets TextComposition events (InterpretKeyDown, the Ime* callbacks)
- **2.3.0** GetContentView() for the VoiceOver (NSAccessibility) bridge

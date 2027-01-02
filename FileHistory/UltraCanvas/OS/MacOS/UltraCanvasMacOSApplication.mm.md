# UltraCanvas/OS/MacOS/UltraCanvasMacOSApplication.mm

- **2.12.2** (2027-01-02) Quit in the application menu and the Dock asks (RequestQuit); the end of a session is told apart by its event's reason
- **2.12.1** (2027-01-02) applicationShouldTerminate: a logout and Quit ask onApplicationExitRequest before AppKit ends the process
- **2.12.0** (2026-12-12) a trackpad's wheel event carries the travel it measured (UCEvent::wheelNotches: its points over kTrackpadPointsPerNotch)
- **2.11.0** the destructor destroys the windows first, while the native application still stands
- **2.10.1** pointerGlobal flipped about the primary screen, as the windows' top-left positions are
- **2.10.0** the host appearance observers installed at start and removed at shutdown (UltraCanvasMacOSHostAppearance.mm)
- **2.9.0** RegisterPlatformBundledFonts: the CoreText registration of the bundled fonts, shared with a tool
- **2.8.0** the monospace font is the system's (SF Mono by Menlo) at the interface size, not Ubuntu Mono 12
- **2.7.0** key presses for an element that draws input method compositions go through the input method (TextComposition events); a click commits a composition in progress
- **2.6.0** shuts the VoiceOver (NSAccessibility) bridge down on exit
- **2.4.0** Mouse-down events now carry AppKit's click count, so the second press of a double-click is delivered as MouseDoubleClick (it was never produced on macOS, leaving every double-click handler dead)
- **2.3.0** RunInEventLoop() commits the CoreAnimation transaction each main-loop iteration, so frames rendered without a Cocoa event reach the screen (previously they waited for the next mouse move)

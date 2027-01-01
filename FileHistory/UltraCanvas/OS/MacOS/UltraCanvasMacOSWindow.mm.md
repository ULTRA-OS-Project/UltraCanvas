# UltraCanvas/OS/MacOS/UltraCanvasMacOSWindow.mm

- **2.16.0** (2026-12-12) RequestAttention: the Dock icon bounces once (requestUserAttention, ended by cancelUserAttentionRequest); SetBadgeCount: the Dock tile's badge label
- **2.15.0** a window moved (SetWindowPosition) or shown asks for its display's backing scale itself and makes its surface anew when it differs, not only when AppKit says so: a window placed on another display before it is shown (the screen-area picker on a second display) draws at that display's scale
- **2.14.0** SetAlwaysOnTop: the floating level, or the normal one again, while the window lives; one level above this application's screen overlay (WindowType::Overlay, the screen-area picker) while that is on screen - a bar meant to lie over the picker was behind it at the floating level
- **2.13.0** a popup's own window with a parent is its child window at its level, not above every window: a window put over the parent covers the menu too
- **2.12.0** a move closes an open menu (ClosePopupsIfWindowMoved): the title bar's press never reaches the program
- **2.11.0** WindowType::Overlay: borderless and above the menu bar and the Dock (the screen saver's level), on every Space, and it takes the keyboard (a borderless NSWindow is never key otherwise) - the screen-area picker
- **2.10.0** the destructor releases the native half, so a window never closed does not leave its NSWindow and delegate behind
- **2.9.0** a dialog is a child window of its parent's NSWindow while both are shown (SetTransientParent, Show, Hide, DestroyNative): kept above its own window, and no longer above every application's at the floating level
- **2.8.0** screen positions are top-left (y down from the top of the primary screen), as on X11 and Windows: SetWindowPosition, GetWindowPosition, GetContentScreenOrigin, GetScreenBounds, a window's create-time position and its moves; a resize keeps the top-left corner. WindowType::Popup and WindowType::Tooltip: borderless, never key, at the pop-up menu level, transparent where they draw nothing, with the system's shadow; a tooltip lets the pointer through
- **2.7.0** WindowType::SessionLock: borderless at the floating level (not enforced)
- **2.6.0** WindowConfig::alwaysOnTop (and a notification) at the floating window level
- **2.5.0** the content view is an NSTextInputClient: an element that draws compositions gets the input method's pre-edit as TextComposition events, its candidate window at the caret
- **2.4.0** the content view hands VoiceOver the window's elements (children, hit test, focus)

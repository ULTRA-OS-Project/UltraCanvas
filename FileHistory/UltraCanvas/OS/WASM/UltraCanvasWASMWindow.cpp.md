# UltraCanvas/OS/WASM/UltraCanvasWASMWindow.cpp

- **2.6.0** (2026-12-27) a wheel event goes on as the travel it measured (UCEvent::wheelNotches) instead of being added up into whole notches here
- **2.5.1** SetWindowSize notes the size at once, as the other platforms do: a dialog fitted to its content was centred with the size it had before, too low on the page
- **2.5.0** a Standard window opened over the page's own is framed like a dialog; the title bar has a close button (WindowCloseRequest) and maximizes or restores the window on a double click; a framed Standard window is fitted into the browser window, and centred in it when it has no position
- **2.4.0** a maximized window follows the browser viewport (FollowViewport), and the page shows no scrollbars under it
- **2.3.0** a dialog's frame: a title bar above its canvas, dragged to move it
- **2.2.0** a click leaves the keyboard with the input method textarea while the window types through it; that focus move is not a window blur
- **2.1.0** the first presented frame is logged with its time since navigation start
- **2.0.0**

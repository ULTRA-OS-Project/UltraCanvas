- **A window opened from another now opens on that window's monitor.**
  A window made with no position opened where the platform puts one: the
  primary monitor on Windows (`CW_USEDEFAULT`) and the main screen on macOS,
  wherever the window it came from was. The MediaViewer's Curves window
  opened on the primary monitor while the viewer was on the second.
  - `UltraCanvasWindowBase::Create()` centres a `Standard` or `Dialog`
    window that has a `parentWindow` and no `x` / `y` on that parent,
    clamped to the parent's monitor. A parent alone had placed nothing on
    Windows and macOS. This fixes every such window at once: the settings
    window kit's dialogs (`UltraCanvasSettingsWindow`, behind the settings
    of UltraFiler, UltraSnip, UltraOffice, UOS-Settings and more), the
    command and localisation editors' windows, UltraFiler's folder export
    and properties windows, UltraMail's and UltraAI's settings, ChatCube's
    settings and location windows, UltraDesktop's application properties,
    and the demo's changelog and info windows.
  - `FindActiveWindow(exclude)` (the focused window, else the first visible
    ordinary one) and `CenterOnActiveWindow()`, for an independent window
    opened from another when the code does not hold the origin. `ShowModal`
    finds the window it opens over with the same lookup.
  - The MediaViewer's Curves window has the viewer's window as its parent
    and is centred on it, so it is also kept above the viewer, a full-screen
    viewer included.
  - DemoApp: the source, documentation and generated-code windows and the
    album's video, audio and media windows open over the demo's window.
  - `WindowPlacementTest` (Xvfb) holds the placement.
  - AGENTS.md, *Core conventions*: "Windows open over the window they come
    from" - the rule, with the calls for a dialog, an independent window
    and a window with a place of its own.

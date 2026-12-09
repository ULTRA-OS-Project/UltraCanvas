- **Media Viewer: full screen, a right-click menu, and a slideshow button that
  says pause.**
  - **Full screen** (`SetFullScreen` / `IsFullScreen` / `ToggleFullScreen`,
    `onFullScreenChanged`): a new button on the toolbar (`media/icons/fullscreen.svg`),
    **F11**, or *Display > Full screen* in the right-click menu shows the file
    on show alone on the whole screen - the window goes full screen and the
    breadcrumb, toolbar, adjustments panel and info bar are put aside. Every
    kind of file, not only pictures. **Escape** ends it and puts the bars and
    the window back (with the Details open, the first Escape closes them).
    A host that hides the viewer's toolbar (the UltraFiler preview) keeps F11
    and gets no menu.
  - **Right-click menu** (`ShowContextMenu`): Previous, Next, Start / Pause the
    slideshow, and *Display* with Full screen (ticked while on) and, for a
    file that zooms, Zoom In, Zoom Out and Fit. The document view, the
    spreadsheet and the text views keep their own menus. On a picture the
    right click used to step back a file; it does so still where the viewer
    has no toolbar of its own.
  - **The slideshow button shows a pause sign while the slideshow plays**
    (`media/icons/slideshow-pause.svg`; tooltip *Pause the slideshow*), and a
    **click on the picture pauses a running slideshow** - nothing else, where
    the picture used to take the click for Next.
  - **An Escape the viewer takes is taken with its release.** Ending full
    screen, the slide show of a deck or the Details panel with Escape used to
    close an `UltraCanvasMediaViewerWindow` too, which closes on the key's
    release.
  - Localisation: *Full screen*, *Start the slideshow* and *Pause the
    slideshow* join the standard set in every language; *Full screen* leaves
    the Web base set for it.
  - The demo's layout audit (`--audit-layout`) counts a toolbar that scrolls
    its items (`ToolbarOverflowMode::Scroll` with its edge chevron) as
    scrolling along its axis, as it counts a visible scrollbar: the viewer's
    row, one button longer, ran past the demo page's width and was reported
    as cut off although the wheel and the chevron reach it.
    `UltraCanvasToolbar::GetOverflowMode` is new for it.
  - Test: `MediaViewerFullScreenTest`.
- **NetworkMonitorTests: the loopback filter check counts only loopback
  sockets.** It asserted that no TCP socket on the machine had the test's
  port numbers once loopback was filtered out, but the snapshot lists every
  process's sockets, and another's connection to a non-loopback address can
  share a local port number; on a CI runner running tests in parallel it did,
  and the check failed with the filter working.

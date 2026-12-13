- **Only one desktop runs at a time.** A second start of UltraDesktop - the
  installer's finish page while a desktop already ran, a Start menu entry,
  the sign-in beside one started by hand - opened a second desktop with a
  second taskbar on top of the first. It now hands over to the desktop
  running and quits (UltraCanvasSingleInstance); a start asked for as the
  sign-in's desktop makes the running one that, so it closes when you switch
  back to the Windows desktop. As the session's shell it runs regardless,
  since UltraCanvasShellGuard takes a shell that quits for a failed one.

# UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandDesktopShell.cpp

- **0.6.0** (2026-12-28) ListScreens says how large a monitor is and which resolution it shows, also where the output has a scale
- **0.5.0** ListScreens says what a monitor is called (wl_output's make and model) and whether it is the computer's own panel
- **0.4.2** ListScreens gives each output its name (wl_output v4), with or without an application (ShellOutput::name)
- **0.4.1** GetPointerPosition answers false: a client is not told where the pointer is on the screen
- **0.4.0** CaptureWindowImage (ext-image-copy-capture-v1 through ext-foreign-toplevel-list-v1)
- **0.3.0** the virtual desktops (ext-workspace-v1); the portals in a file of their own
- **0.2.0** the window list, the monitor and the reserved edges (wlr-foreign-toplevel, wlr-layer-shell); the screens from the shell connection's outputs where there is no application; KillProcess shared; the backend entry points added since phase 1
- **0.1.0**

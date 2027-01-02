# UltraCanvas/OS/Linux/Wayland/UltraCanvasWaylandApplication.cpp

- **0.6.4** (2027-01-02) the compositor gone: onDisplayLost before the application ends (ConnectionLost)
- **0.6.3** (2027-01-02) a signal's exit request wakes the waiting loop (SetSignalWakeDescriptor)
- **0.6.2** (2026-12-30) the watch on the settings folder ends before the application does
- **0.6.1** virtualKey of a letter key under a layout without Latin letters: the letter another layout has on it, so Ctrl+C is Ctrl+C in Russian too
- **0.6.0** smooth scrolling goes on as the travel it measured (UCEvent::wheelNotches, marked wheelTouchpad from fingers) instead of being added up into whole notches here; a wheel's discrete step carries its one notch
- **0.5.1** an output's size in millimetres is kept
- **0.5.0** the session lock (ext-session-lock-v1); xdg_wm_base at version 3 for popups that move
- **0.4.0** DetectHostAppearanceNative (LinuxHostAppearance) and the config folders' watch
- **0.3.0** xdg-activation (RaiseAndFocus); the keyboard window
- **0.2.0** the layer shell global; FindOutputAt
- **0.1.0**

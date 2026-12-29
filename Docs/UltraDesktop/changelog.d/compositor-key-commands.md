- **The desktop's shortcuts work under a Wayland compositor.** There no program
  may take a key for itself, so Super, Super+V and the others did nothing under
  labwc or sway. `UltraDesktop --command <name>` asks the running desktop for
  the applications, the clipboard panel, a screenshot, the lock, the running
  programs or the settings; a key binding of the compositor runs it. `applications`
  also closes the window it opened. ULTRA OS's session binds them all.

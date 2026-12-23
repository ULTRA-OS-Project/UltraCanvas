- **Scripts that control other applications** (`Docs/ArtCreator/Scripting.md`,
  *Other applications*). `application("UltraPaint")` opens files, chooses from
  menus, fills in dialogs and presses buttons in any UltraCanvas application
  that runs one copy at a time. One that is not running is started, after
  asking; and each asks, once, whether ArtCreator may control it. *Script >
  Script Permissions* lists what has been allowed and takes it back.
- **Scripts of other applications draw in ArtCreator**, too, once you allow it:
  they find the same `document` as a script of its own, in the window used
  last. One undo step, and nothing left behind when the script fails.

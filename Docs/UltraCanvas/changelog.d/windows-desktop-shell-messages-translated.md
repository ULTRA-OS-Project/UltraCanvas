- **Windows: the desktop shell's failure messages are in the chosen
  language.** `UltraCanvasWindowsDesktopShell.cpp` answered 38 failures and
  two device warnings in English whatever the language - why a program could
  not be ended, a screenshot or a window's picture not taken, a Store
  application not started, a shortcut not registered, the desktop switch or
  the way back refused, the session not ended or locked, the display settings
  not opened. All of them go through `Tr` / `TrF` now, their numbers and names
  as placeholders: 34 standard texts, drafted in every language (one,
  *Could not write "{0}".*, was UltraDesktop's own and moves to the standard
  set with its translations).

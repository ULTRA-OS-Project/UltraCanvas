- **Programs of the Linux packages start with the computer.** Their entry in
  the startup list named the program itself, which does not find the package's
  libraries, so nothing started. It now names the package's launcher script,
  and an UltraStore runtime with its library path (`UltraCanvasLaunchAtLogin`
  1.1.0; ChatCube, UltraToDo).
- `LaunchAtLoginEntry::background` for a program without a window (on macOS
  started as itself, not through `open`), `LaunchAtLoginAvailable(entry)`, and
  `LaunchAtLoginArguments(entry)` to start now what the entry starts at the
  next sign-in.

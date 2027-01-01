# UltraCanvas/include/UltraCanvasSingleInstance.h

- **1.10.0** (2026-12-04) a start takes its monitor along: the window it brings forward opens, or moves, there (UltraCanvasLaunchScreen.h)
- **1.9.0** scripts of other applications can control this one, with its user's leave (UltraCanvasScriptBridge.h, SetScriptable)
- **1.8.0** TakeOverOlderCopies / SetOnYield / CompareVersions: a newer build takes over from an older copy instead of raising it
- **1.7.0** HandOffMessage: the terminal's line about the running copy, translated
- **1.6.0** RunAlreadyRunningAlert says why the running copy did not come forward
- **1.5.0** BringToFront brings the window to the virtual desktop in view
- **1.4.0** the listening copy rejoins the bus when it loses it (the broker's host ended): a later start is handed over again instead of saying "already running"
- **1.3.0** Claim retakes the lock while it waits for an answer, so a copy still ending does not make it say "already running"
- **1.2.0** answered from the bus thread; Listen before the start-up files are opened
- **1.1.0** MakeOpenRequest / ListenOpen: the second start's files go to the running copy, as absolute paths
- **1.0.0**

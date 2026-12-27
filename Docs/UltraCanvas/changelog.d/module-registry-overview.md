- **The module registry lists only modules.** `Masterfile_modules.md` no
  longer counts the file-type plug-ins and NetworkMonitor as modules of their
  own: both are now sections of the UltraCanvas entry (§1) - the plug-ins are
  the framework's format support, reached through FileLoader, and
  NetworkMonitor serves UltraNetMonitor's view rather than other
  applications. The modules after them are renumbered (UltraNet §4 to AudioFX
  §20), and every reference to a registry section number in the docs and
  sources follows.
- **New: `Docs/Modules/ModuleOverview.md`**, every ULTRA OS module besides
  UltraCanvas in one table - a line each and its registry section - followed
  by a section per module: purpose, what it offers, what it is built on, its
  status and where its code and docs are.

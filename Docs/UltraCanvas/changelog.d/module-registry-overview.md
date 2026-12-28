- **The module registry lists only modules, and every module.**
  `Masterfile_modules.md` no longer counts the plug-ins and NetworkMonitor as
  modules of their own: both are now sections of the UltraCanvas entry (§1),
  and the modules after them are renumbered (UltraNet §4 to AudioFX §20);
  every reference to a registry section number in the docs and sources
  follows. PixelFX (§21), IODeviceManager (§22, until now a part of the
  UltraCanvas entry) and SmartHome (§23) are registered as modules of their
  own.
- **Every plug-in is named in the registry.** The old plug-in entry named
  eight folders, one of which does not exist; §1's *Plug-ins section* now
  describes all sixteen folders of `UltraCanvas/Plugins/` - elements,
  file formats, module providers - with how each is reached and its docs.
- **AGENTS.md lists every module** (it named seven of the twenty-three), with
  its registry section, and the parts inside UltraCanvas an agent must not
  rebuild: the plug-ins, NetworkMonitor and the framework services.
- **New: `Docs/Modules/ModuleOverview.md`**, every ULTRA OS module besides
  UltraCanvas in one table - a line each and its registry section - followed
  by a section per module: purpose, what it offers, what it is built on, its
  status and where its code and docs are.
- **UltraDatabase's drivers are where the docs say.** The registry and the
  module's README put the drivers "under `Plugins/UltraDatabase/`" behind an
  `IDatabaseDriverPlugin`; that directory does not exist and the interface is
  `IUltraDbDriverPlugin`. Every driver is compiled into the module from
  `UltraCanvas/core/UltraDatabase/`; loadable driver plug-ins are planned.
  The registry also listed asynchronous queries as planned - they are built
  (`UltraDb_QueryAsync`); connection pooling is what is still to come.

- **Windows: a Store application that nobody would draw is not started, and
  says why.** With a desktop instead of Explorer on Windows 10 no one holds
  the session's shell window, and a Microsoft Store application proper - a
  core window in a frame the shell's host draws - is activated into a window
  that never shows. `LaunchApplication` / `OpenApplication` reported such a
  start as a success all the same: where `ActivateApplication` failed, the
  Applications folder ran the same activation and called it started. They
  fail now, with the sentence the Settings links fail with (one standard
  text for the three, reworded to fit them and drafted in every language).
  - Only what needs the host is refused. The installed manifest of the
    package says which kind an application is
    (`WindowsPackage::KindOfApplication`, `UltraCanvasWindowsPackage.h`: the
    family's packages through `GetPackagesByPackageFamily`, the
    `<Application>` by its Id): a class of its own as entry point, or a start
    page, is drawn by the host; `Windows.FullTrustApplication`, or a
    `uap10:RuntimeBehavior` such as `packagedClassicApp`, is a desktop
    program with a window of its own (Windows Terminal, a Windows App SDK
    application) and starts as ever, as does a desktop program's
    AppUserModelID.
  - An application whose manifest does not say is tried, and refused with
    the same reason when the activation fails.
  - `DesktopShellTest` holds the manifest reading to those rules, and on
    Windows checks that the installed Settings is of the hosted kind.

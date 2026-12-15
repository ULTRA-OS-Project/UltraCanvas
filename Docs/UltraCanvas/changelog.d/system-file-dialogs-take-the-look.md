- **The system's Open, Save and Select Folder windows take the application's
  look.** They followed the desktop's setting - or, on Windows, were light
  whatever it was - so an application in its own dark look opened a white
  Save window. Before every such dialog the platform is now told the look
  the application has:
  - Linux (GTK 3): the dark half is asked for
    (`gtk-application-prefer-dark-theme`) and a theme that has the look is
    chosen - the desktop's own, its `-dark` sibling, or the built-in Adwaita.
    The request alone is dropped without a word by a theme with no dark half
    (Yaru) or one named in the settings but not installed.
  - Windows: the process's preferred app mode is forced dark or light
    (uxtheme's `SetPreferredAppMode`, Windows 10 1903 and later; older
    builds are left alone).
  - macOS: each `NSOpenPanel` / `NSSavePanel` is given the Aqua or Dark Aqua
    appearance.
  - Seen on Linux in both looks. The Windows and macOS halves are written
    from the platforms' documentation and built by CI, not seen on a
    machine.

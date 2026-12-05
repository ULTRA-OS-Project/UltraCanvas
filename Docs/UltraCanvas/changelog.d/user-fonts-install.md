- **Installing a font for the user (`UltraCanvasUserFonts.h`, new).**
  `InstallUserFontFile` copies a TrueType or OpenType file into the user's
  own font folder and tells the system, so every program started afterwards
  finds it, and registers it in the calling program at once; no
  administrator is asked. `UninstallUserFontFile` takes it away again - only
  ever a file in that folder, never a system font or a file reached through
  a link or a `..` out of it - and `IsUserFontFile`, `GetUserFontFiles`,
  `GetUserFontDirectory` and `UserFontInstallAvailable` answer around them.
  What the file is decides, not its name: a failed download saved as `.ttf`,
  a web font, a Type 1 or a bitmap font is refused. Linux and the BSDs use
  `$XDG_DATA_HOME/fonts` and rebuild its fontconfig cache; Windows 10 1809
  and later the per-user `%LOCALAPPDATA%\Microsoft\Windows\Fonts` with its
  HKCU `Fonts` value, `AddFontResourceEx` and `WM_FONTCHANGE`; macOS
  `~/Library/Fonts`. Not available in a Flatpak, a Snap, an MSIX package or
  an App Sandbox, nor on Android, iOS and WebAssembly. The first step
  towards FontFinder, the font browser. `UserFontsTest` installs, replaces,
  refuses and uninstalls in a private `XDG_DATA_HOME` and checks a fresh
  fontconfig finding the font and losing it again.

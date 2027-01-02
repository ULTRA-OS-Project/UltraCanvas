# Apps/UOSSettings

UOS-Settings, the ULTRA OS settings application. See
[`Docs/UOSSettings/README.md`](../../Docs/UOSSettings/README.md).

| File | What it is |
|---|---|
| `main.cpp` | Entry point (`--version` prints the version) |
| `ui/UOSSettingsWindow.*` | The ULTRA OS logo over the page tree (`media/icons/desktop/ultraos-logo-text-light.png`, `-dark.png` in a dark look), the sections (`media/icons/settings/`) and every page |
| `ui/UOSSettingsPictureChoice.*` | One choice of a few, each with its picture |
| `ui/UOSSettingsPictures.*` | The pictures, drawn as SVG in the colours of the theme |
| `../UltraDesktop/ui/UltraDesktopSettings.cpp` | Compiled in: the desktop's settings file |
| `UOS-Settings.desktop` | Freedesktop entry |

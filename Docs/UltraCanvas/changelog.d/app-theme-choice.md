- **An application's own look: System, Light or Dark, whatever the desktop shows.** The theme followed
  the desktop (and `Appearance.conf` over it) and nothing let one application differ. Now
  `UltraCanvasApplication::SetAppLook("system" | "light" | "dark")` / `GetAppLook()` keep one
  application's look in `Appearance.<App>.conf` beside `Appearance.conf` - `<App>` the name given to
  `Initialize`, a path (`argv[0]`) counted by its last part - and the application applies it over the host
  on every read: after `Appearance.conf`, before the `ULTRACANVAS_HOST_APPEARANCE` override, the source
  gaining `+app`. So the theme policy, an `Own` provider, the elements that follow the theme and the host
  appearance handlers all take it with no code in the application; a choice re-styles every window at
  once, the file is watched (a second instance follows), and "system" removes the file.
  - `AppearanceSettings::FileNameFor` / `FilePathFor` / `LoadFor` / `SaveFor`; `ApplyTo(host, mark)`.
  - **The control for it** (`UltraCanvasAppLookChoice.h`): `CreateAppLookDropdown`,
    `CreateAppLookSegments`, `AppLookMenuItem` (a "Theme" submenu of three radio items),
    `MakeAppLookPage` / `MakeAppLookRow` for a SettingsPageKit settings window, and `ShowAppLookDialog`
    for an application with no settings screen. Each shows the look in force, applies a choice at once and
    follows a change made elsewhere; a look that cannot be saved is said, with the system's reason.
  - The words are in the standard set for all 30 languages ("look|Theme", "look|Light", "look|Dark" and
    the three sentences), so no application's catalogue grows.
  - `HostAppearanceTest`: the file's name, `+app` over the desktop's choice, the round trip, the file
    gone at System. Docs: `UltraCanvasAppLookChoice.md`, *The application's own look* in
    `UltraCanvasTheme.md` and `UltraCanvasHostAppearance.md`.

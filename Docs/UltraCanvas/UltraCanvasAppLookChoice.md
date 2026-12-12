# UltraCanvas App Look Choice Documentation

## Overview

**UltraCanvasAppLookChoice** is the choice every UltraCanvas application
offers for its own look - the theme of this one application, whatever the
desktop says:

```
Theme   [ System v ]        System | Light | Dark
```

**System** follows the desktop (and `Appearance.conf` over it); **Light** and
**Dark** hold for this application alone. The setting itself is the
application's - `UltraCanvasApplication::GetAppLook` / `SetAppLook`, kept in
`Appearance.<App>.conf` and applied over the host, so the theme policy and
every element that follows the theme take it without the application doing
anything else (*The application's own look* in
[`UltraCanvasTheme.md`](UltraCanvasTheme.md)). What is here is the control for
it, in the forms a settings screen comes in.

**File Location**: `include/UltraCanvasAppLookChoice.h`
**Version**: 1.0.0
**Author**: UltraCanvas Framework

## Features

- ✅ **One line in an application**: a dropdown, a segmented control, a menu
  entry, a settings page or a dialog - each complete, nothing to wire
- ✅ **Applied at once**: every window re-styles as the choice is made, and
  the next start begins with it
- ✅ **For this application alone**: the desktop and the other applications
  stay as they are
- ✅ **Never out of step**: each control shows the look in force and follows
  a change made elsewhere - another of these controls, a second instance of
  the application (the file is watched)
- ✅ **Translated**: Theme, System, Light, Dark and the note are in the
  standard set of every language; an application's catalogue needs nothing
- ✅ **A failure is said**: a look that cannot be saved still holds for the
  run, and a dialog says why it will not survive it

## The setting

```cpp
UltraCanvas::UltraCanvasApplication* app = UltraCanvas::UltraCanvasApplication::GetInstance();
std::string look = app->GetAppLook();          // "system", "light" or "dark"
std::string why;
bool saved = app->SetAppLook("dark", &why);    // applied at once; false: not saved, `why` says so
```

`SetAppLook` writes the `look` line of `Appearance.<App>.conf` in the
UltraCanvas settings folder - `<App>` is the name the application gave
`Initialize` - and re-reads the host, so the change reaches the theme policy
(`FollowHost` and an `Own` provider alike), the elements that follow the
theme and the host appearance handlers. `"system"` removes the file. The
`ULTRACANVAS_HOST_APPEARANCE` override still wins for one run. An application
fixed at `ThemePolicy::Light` or `Dark` is not changed by it.

## The controls

| Function | What it gives | For |
|---|---|---|
| `CreateAppLookDropdown(id, width, height)` | a dropdown of the three looks | a form row beside a "Theme" label |
| `CreateAppLookSegments(id, width, height)` | a segmented control: System \| Light \| Dark | a toolbar or a wide row |
| `AppLookMenuItem()` | a "Theme" submenu of three radio items | a menu bar or a popup menu |
| `AppLookMenuItems()` | the three radio items alone | a menu of the application's own |
| `MakeAppLookPage(id)` | a whole page: title, three radio choices, a note | a `SettingsPageKit` settings window |
| `MakeAppLookRow(id)` | "Theme  [dropdown]" on one line, in the kit's look | a kit page that has other controls |
| `ShowAppLookDialog(parent)` | a small dialog with the three choices and Close | an application with no settings screen |

```cpp
std::shared_ptr<UltraCanvas::UltraCanvasContainer> row = UltraCanvas::CreateContainer("row", 0, 0, 400, 32);
row->AddChild(UltraCanvas::CreateAppLookDropdown("my-theme"));          // System | Light | Dark, applied at once
row->AddChild(UltraCanvas::CreateAppLookSegments("my-theme-segments"));

std::vector<UltraCanvas::MenuItemData> viewItems;
viewItems.push_back(UltraCanvas::AppLookMenuItem());                    // View > Theme > System / Light / Dark

UltraCanvas::UltraCanvasWindowBase* window = nullptr;
UltraCanvas::ShowAppLookDialog(window);                                 // the dialog, over the window
```

In a settings window built with the kit, the page goes under the
application's Display section:

```cpp
std::shared_ptr<UltraCanvas::UltraCanvasContainer> page = UltraCanvas::MakeAppLookPage("my-set-theme");
std::shared_ptr<UltraCanvas::UltraCanvasContainer> line = UltraCanvas::MakeAppLookRow("my-set-theme-row");
```

## A control of the application's own design

An application that lays the choice out in its own look - radio buttons in
its own colours, a card on its settings page - uses the words and the two
calls the controls above are made of, so it behaves as they do:

```cpp
const std::vector<std::string>& looks = UltraCanvas::AppLookNames();     // "system", "light", "dark"
std::string caption = UltraCanvas::AppLookCaption();                     // "Theme"
std::string label = UltraCanvas::AppLookLabel("dark");                   // "Dark"
std::string intro = UltraCanvas::AppLookIntro();                         // "The colours of this application:"
std::string note = UltraCanvas::AppLookNote();                           // what System means
std::string now = UltraCanvas::CurrentAppLook();                         // the look in force
UltraCanvas::ChooseAppLook("light");                                     // SetAppLook, a failure said in a dialog
```

UltraPaint's settings window (`Apps/UltraPaint/UltraPaintSettingsDialog.cpp`,
Display > Theme) and UltraVideo's eye menu are built this way.

## Which control an application uses

- A settings window with a tree of pages: `MakeAppLookPage` under Display
  (UltraMail, UltraSnip, UltraAI).
- A settings dialog or page with rows: `CreateAppLookDropdown` in a row of
  the application's own, captioned `AppLookCaption()` (UltraViewer,
  UltraClipboard, UltraStore, UltraSocial).
- A menu bar: `AppLookMenuItem()` in View or the configuration menu
  (UltraTexter, UltraFIBU).
- No settings screen: a button captioned `AppLookCaption()` that calls
  `ShowAppLookDialog(window)` (UltraWeb, UltraNetMonitor, UltraPassword).

An application whose look is a setting of its own design (UltraFiler's
display mode, UltraOffice's theme, ChatCube's Look) keeps it; the desktop-wide
look is UOS-Settings > Appearance > Look, which writes `Appearance.conf`.

## Related

- [`UltraCanvasTheme.md`](UltraCanvasTheme.md) — the theme, the policy, *The application's own look*
- [`UltraCanvasHostAppearance.md`](UltraCanvasHostAppearance.md) — the host value the look is applied over (`+app`)
- [`UltraCanvasProxySettings.md`](UltraCanvasProxySettings.md) — the other shared setting with a dialog and a settings page of its own

# Apps/UltraDesktop/ui/UltraDesktopAppStarter.h

- **0.10.2** Close() and IsFocused(), for the key that opens and closes it
- **0.10.1** Open(over): on the desktop's monitor - the new window was measured and centred on whichever monitor the platform first put it on
- **0.10.0** the display switch as icons, the cards first and the default; a settings button (Hooks::openSettings); the cards' style and heading size (Hooks::cardStyle, Hooks::headingSize, SetCardLook); applications dropped on the window are added (Hooks::added, AddFiles), Remove from Apps window (Hooks::hidden, RemoveApp, the Delete key), Properties with how an application starts (Hooks:: startOptions, ShowProperties)
- **0.9.0** one grid of columns for every tile (a sub-category takes its tiles' columns; the group boxes share them across the window); the icon's plate is a choice (Hooks::iconPlate, off to begin with); SetOptions
- **0.8.1** in front and active when it opens, and when it is asked for again while open (it came up behind the desktop on Windows, and a minimised one stayed minimised)
- **0.8.0** the tree beside a list is back, as a third display
- **0.7.0** a second display: group boxes (Pinned, Recently used apps, the ULTRA OS app suite, the categories in pairs), and the switch between it and the cards; the suite's group
- **0.6.0** a card per category (bar, name, count, tiles on plates), the window as high as the cards need; the tree-and-list view and the view switch are gone
- **0.5.0** the colours from the theme in force (UltraCanvasTheme), and again when it changes while the window is open (ApplyLook)
- **0.4.0** an application dragged onto another category (or moved by its menu) stays there; a big Start-menu folder is a category
- **0.3.0** categories and sub-categories, Recent, the tiles and the tree-and-list views, read off the UI thread after the window is open; names wrap on the tiles
- **0.2.0** pin to the taskbar
- **0.1.0**

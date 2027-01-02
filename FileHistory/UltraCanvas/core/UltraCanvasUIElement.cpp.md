# UltraCanvas/core/UltraCanvasUIElement.cpp

- **4.6.1** (2027-01-01) a border's radius may be the theme's (ThemeRadius); a popup's rounded corners stay transparent
- **4.6.0** (2026-12-30) IsPointerOver
- **4.5.2** InvalidateRect asks for every pixel the element is drawn on, also at a fraction of a pixel
- **4.5.1** FollowThemeDefault lives here: one for the process, on Windows too
- **4.5.0** ForgetDestroyedWindow: the pointer only, down the element's children
- **4.4.0** SetAccessibleName/Description, NotifyAccessibility for screen readers
- **4.2.0** a borderless background is drawn with the element's corner radius (SetBorderRadius), so a rounded box needs no border.
- **4.1.2** MapFromLocal/MapToLocal: with an explicit target parent, stop the ancestor walk BEFORE folding in the target's own placement offset (it was added one level too many). nullptr/window-frame callers are byte-for-byte unchanged.

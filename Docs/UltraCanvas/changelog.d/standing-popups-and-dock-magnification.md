- **A toolbar's items grow under the pointer, as a dock's do.**
  `ToolbarAppearance::enableMagnification`, `magnificationScale` and
  `magnificationRadius` were there and did nothing. Now the item pointed at
  grows to the scale and its neighbours less, each standing on the edge the bar
  lies on, and the point under the pointer stays where it is.
  `UltraCanvasToolbar::Magnify`, `IsMagnified` and `GetItemRestBounds` are for
  a host that lays out several toolbars as one dock; the arithmetic is
  `ItemMagnification` (`UltraCanvasItemMagnification.h`).
- **A popup can stand**: `PopupElementSettings::standing` is for a part of a
  window that stays open above the other programs' windows - a desktop's dock.
  Neither Escape nor a click elsewhere closes it, `GetActivePopupElement` does
  not name it, menus open above it, and its window tells the window manager that
  it is a dock. It is drawn with soft, transparent edges on Wayland, on X11 with
  a compositing manager and on Windows, where its window is a layered one
  (`UltraCanvasWindowsLayeredPixels.h`, which `WindowsLayeredPixelsTest` reads
  back from the screen); on X11 without a compositing manager its outline is cut
  anew whenever it changes.
- `UltraCanvasWindowBase::SetPopupInputRegion` says which parts of a popup's
  own window take the pointer; what is left out lets it through to the window
  behind (X11's input shape, Wayland's input region, the layered window's
  transparent pixels on Windows).
  `ShowsTransparency` and `TakesInputRegion` say whether a window can do either.
- `UltraCanvasButton::SetIconScale` draws a button's icon larger for the moment
  without a new layout, from one picture made for the largest size; a button
  without an icon has its text grow.

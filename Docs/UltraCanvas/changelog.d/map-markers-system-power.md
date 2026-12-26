- **Many places on one map.** `UltraCanvasMapView::SetMarkers` draws a list of
  `MapMarker` - a colour, a size, a circle or a diamond, a tooltip - over the
  tiles, and `onMarkerClicked` says which one was clicked. `DrawMap` takes the
  same list. UltraAI's Ultra AI Pool map uses it.
- **Idle time and battery on Windows and macOS.**
  `UltraCanvasSystemPower::GetIdleSeconds`, `IsIdleInhibited` and
  `IsOnBattery` answered "not available" there; they now read the system.

- **Eleven clock designs on the gauge element.** `UltraCanvasGaugeDiagramElement`
  in `GaugeMode::AnalogClock` takes `SetClockDesign`: a station clock, a minimal
  one, Roman numerals, rings and flaps - until now UltraDesktop's own - and, new,
  a pilot's watch, a Bauhaus dial, a sky with the sun and the moon, a clock
  radio's red segments and plain figures. `SetClockSeconds(false)` leaves the
  seconds out, `SetClockHours` counts 12 or 24, `SetClockCompact` makes the
  classic dial fill the element. `UltraCanvasGaugeClockDesigns.h` lists them with
  their names and ids; the demo shows them on **Gauges > Clocks**.
- **`UltraCanvasGalleryPicker::SetPictureBackground`**: the ground the pictures
  lie on, white until set. A title wider than its tile is drawn smaller, not cut.

- **A colour picker without the alpha channel has no transparent tile**:
  `SetShowAlpha(false)` took the alpha slider away, but the small checkerboard
  tile at the swatches stayed, and a click on it made the colour transparent -
  in UltraFiler's settings, the palette editor, the smart home device control
  and UltraPaint's *Adjust > Tint*. A picker with the alpha channel keeps it.
- **A disabled Primary, Danger or Success button is quiet under a dark theme**:
  the `ButtonStyles` presets kept the light window's light grey for it, so a
  greyed-out *Apply* or *OK* was the loudest thing in a dark window. It is the
  theme's panel with faint ink now; under a light theme nothing changes.

# UltraCanvas/include/UltraCanvasColorPicker.h

- **1.15.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.15.0** (2026-12-29) while the alpha channel is hidden (SetShowAlpha(false)) the picker offers no transparent colour: no transparent tile, and the hex code is #RRGGBB
- **1.14.0** SetSaveSpace: on the colour circle (Ring) design the swatch / hex block under the circle rises into the circle's free bottom corners, a margin clear of the ring; the hex field takes the block's bottom line (the HSV/HSL/RGB dropdown above it)
- **1.13.0** a transparent tile in the free bottom-left corner of the swatch pair: left/Select click makes the foreground transparent, right/Adjust click the background (alpha 0, colour kept); the swatch pair with its two corners forms a square; the eyedropper button is as tall as the text fields
- **1.12.0** HueLightnessSliders: a third, transparency bar under the colour and intensity bars while the alpha channel is shown (SetShowAlpha)
- **1.11.0** ColorPickerStyle::FromTheme, ApplyTheme: the picker follows the theme; a SetStyle by hand stops the following
- **1.10.0** SetSurfacePreview / ClearSurfacePreview: a colour hovered elsewhere (a palette swatch) floods the surface, as hovering the picker's own swatches does
- **1.9.0** SetShowBackgroundColor(false): a foreground-only picker - one swatch, no swap arrow, the right button edits the same colour
- **1.8.1** ColorPickerWheelStyleName / ColorPickerWheelStyleFromName: the designs by the names a settings file keeps them under
- **1.8.0** the design selector offers the colour + brightness sliders too; the HSV/HSL/RGB tabs collapse with the channel sliders; SetAutoHeight: the widget's height follows its content; onSlidersExpandedChanged reports the user opening or folding them
- **1.7.0** ColorPickerStyle::Light() for a light window, Dark() for the default
- **1.6.1** the HSV/HSL/RGB dropdown is a real UltraCanvasDropdown, not painted
- **1.6.0** optional design selector: a dropdown in the top-right corner (colour circle / colour slider + square / colour rectangle)
- **1.5.1** the SV / hue x lightness marker is grabbed where it overhangs the area; every drag captures the mouse
- **1.5.0**

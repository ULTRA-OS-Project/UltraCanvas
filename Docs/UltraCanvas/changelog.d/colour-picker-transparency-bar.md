- **The colour picker's slider design has a transparency bar.**
  `UltraCanvasColorPicker` with `ColorPickerWheelStyle::HueLightnessSliders`
  shows a third bar under the colour and intensity bars while the alpha
  channel is shown (`SetShowAlpha`, on by default): the current colour from
  fully transparent (left) to opaque (right) over a checkerboard, its handle
  the colour as it is. A drag on it sets the alpha (with the right button, the
  background colour's, as the other bars do); `SetShowAlpha(false)` removes it
  and `PreferredHeightForWidth` counts it. `ColorPickerDesignSelectorTest`
  checks both ends and the height; `ColorPickerAutoHeightTest` follows the
  taller bar block.

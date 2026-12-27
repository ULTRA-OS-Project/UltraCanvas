- **AudioFX has a limiter and two equalisers.** `AudioFX_Limit` turns the volume
  down shortly before a peak, so that no sample is above the ceiling and none is
  cut off; with a gain in front it makes a track louder. `AudioFX_Equalize` takes
  any number of bands (peak, shelves, passes, notch), and
  `AudioFX_GetEqualizerCurve` gives the curve to draw. `AudioFX_GraphicEqualizer`
  has ten bands an octave apart, and each gets exactly the gain its slider says,
  however its neighbours are set. `AudioFX_HighShelf` is the treble control to go
  with the bass.
- **Demo, Audio FX:** limiter, treble boost, equalizer and graphic equalizer in the
  playground, in every language. In a small window the page no longer cuts off the
  player and the last options, and a value with a decimal comma ("0,45") is written
  right: whole numbers read "6," before.

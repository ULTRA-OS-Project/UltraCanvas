- **AudioFX measures loudness and reduces noise.** `AudioFX_MeasureLoudness` gives
  the loudness as broadcasters and streaming services measure it (LUFS, ITU-R
  BS.1770-4 and EBU R 128): the whole sound, its loudest moments, the range
  between quiet and loud, and the true peak between the samples.
  `AudioFX_NormalizeLoudness` brings a sound to a loudness without pushing a peak
  above a limit. `AudioFX_ReduceNoise` makes steady noise quieter - hiss, a fan,
  hum - after `AudioFX_LearnNoise` has heard it alone, or by finding it itself.
  - KissFFT, which the spectrogram already uses, is compiled into the module.
- **Demo, Audio FX:** *Match loudness*, *Noise reduction* and *Hiss test*
  in the playground, in every language, and a line that says how loud the track
  is before and after an effect.

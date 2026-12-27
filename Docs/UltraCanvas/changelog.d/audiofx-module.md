- **AudioFX is a module every application can use.** The 18 effects that lived
  inside the Demo's playground - gain, normalize, compressor, fades, low-pass,
  high-pass, band-pass, bass shelf, echo, reverb, tremolo, flanger, vibrato,
  saturation, bit crush, speed, reverse - are functions of the shared core now
  (`AudioFX/AudioFX.h`, target `AudioFX`), on every platform and without any
  third-party library. `AudioFXEffectChain` runs several in a row,
  `AudioFX_GetWaveform` gives a waveform display its envelope, and
  `UltraCanvasAudioFXBridge.h` loads, saves and plays through the framework's
  own sound.
  - Corrected on the way: a filter tuned above half the sample rate (15 kHz on a
    16 kHz recording) no longer runs away into noise; bit crush keeps silence
    silent instead of moving it to a constant level; speeding a sound up no
    longer folds its treble back as tones that were never there; one broken
    sample no longer ruins the rest of the track.
  - Echo and reverb can add a tail (`tailSeconds`), so that they ring out after
    the sound has ended.
  - The Demo's *Audio FX* page runs the module; its documentation, diagram and
    the module registry say what is built and what is planned.

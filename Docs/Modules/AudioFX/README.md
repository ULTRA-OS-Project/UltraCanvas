# AudioFX

## Contents

- [What it is](#what-it-is)
- [A first example](#a-first-example)
- [The buffer](#the-buffer)
- [Results](#results)
- [The effects](#the-effects)
  - [Compressor, limiter, echo and reverb](#compressor-limiter-echo-and-reverb)
  - [Gate](#gate)
  - [Tempo and pitch](#tempo-and-pitch)
  - [Equalisers](#equalisers)
  - [Loudness](#loudness)
  - [Noise reduction](#noise-reduction)
- [Several effects in a row](#several-effects-in-a-row)
- [Loading, saving and playing](#loading-saving-and-playing)
- [Drawing the waveform](#drawing-the-waveform)
- [Speed and threads](#speed-and-threads)
- [Building and linking](#building-and-linking)

## What it is

AudioFX is the UltraCanvas module for effects on decoded sound: a buffer of
float samples, one function per effect, a chain that runs several in a row, and
the envelope a waveform display draws. It is part of the framework's library on
every platform, so an application that links UltraCanvas has it already. The one
piece of third-party code in it is KissFFT (BSD), which the noise reduction and
the time stretch use and which is compiled in: there is no library to install.

It works on whole buffers in memory: a clip, a recording, a track. It does not
process sound while it plays or records, and it does not read a file in pieces.

| | Built | Planned |
|---|---|---|
| Volume and dynamics | Gain, normalize, match loudness, compressor, limiter, gate, fades | Expander, automatic gain, limiting the peaks between the samples |
| Filters | Low-pass, high-pass, band-pass, low shelf, high shelf | De-esser |
| Equalisers | Parametric (any number of bands), graphic (ten bands), the curve to draw | |
| Delay and reverb | Echo, reverb | Convolution reverb |
| Modulation | Tremolo, flanger, vibrato | Chorus, phaser |
| Distortion | Saturation, bit crush | |
| Time and pitch | Speed (tempo and pitch together), tempo alone (time stretch), reverse | Pitch alone, as one function |
| Measuring | Loudness (LUFS), loudness range, true peak, peak, waveform envelope | Spectrum, tempo (BPM), silence detection |
| Clean-up | Noise reduction, for steady noise | Clicks and pops |
| Editing | | Cut, join, mix, change of sample rate and channels |
| Synthesis | | Tones, sweeps, noise |
| Processing | Whole buffers, effect chains | Streams in blocks, for long files and live sound |

"Planned" means there is no code for it yet: the *Built* column is the whole
module today, 26 effects with the measuring and the chains.

## A first example

An application links UltraCanvas and includes the bridge, which brings the
module with it:

```cpp
#include "UltraCanvasAudioFXBridge.h"
using namespace UltraCanvas;

bool MakeVoiceClearer(const std::string& source, const std::string& target) {
    AudioFXBuffer buffer;
    if (AudioFXResult loaded = AudioFX_Load(source, buffer); !loaded) {
        debugOutput << loaded.message << std::endl;
        return false;
    }
    AudioFX_HighPass(buffer, 80.0f);                            // the rumble goes
    AudioFX_Compress(buffer, AudioFXCompressorParams::Vocal()); // loud and quiet closer together
    AudioFX_Normalize(buffer, -1.0f);                           // as loud as it can be
    return AudioFX_Save(buffer, target);
}
```

## The buffer

```cpp
AudioFXBuffer buffer;
buffer.sampleRate = 48000;
buffer.channels = 2;
buffer.samples = { 0.0f, 0.0f, 0.5f, -0.5f };   // two frames: left, right, left, right

size_t frames = buffer.GetFrameCount();         // 2
double seconds = buffer.GetDuration();          // 2 / 48000
bool usable = buffer.IsValid();                 // a rate, channels and whole frames
```

Samples run from -1.0 to 1.0 at full scale. Results are **not** limited to that:
a gain, an echo or a bass boost can lift them above 1.0, where a file or a player
would clip them. `AudioFX_GetPeak` says whether it would, `AudioFX_Normalize`
brings it back.

## Results

Every function returns an `AudioFXResult`, which is true when it worked:

| Code | Meaning |
|---|---|
| `Ok` | Done |
| `EmptyBuffer` | No samples, half a frame, or a sample rate or channel count of zero |
| `InvalidArgument` | A parameter outside its range; the message names it |
| `OutOfMemory` | The result does not fit, for instance a very long tail |
| `NotSupported` | This build reads or writes no such file (loading and saving only) |
| `IoError` | The file could not be read or written (loading and saving only) |

A refused call leaves the buffer as it was. The message is English, meant for a
log and not for a window.

A sample that is not a number (NaN or infinity) is treated as silence, so one
broken sample cannot run through a filter or an echo into the rest of the track.

## The effects

Each one changes the buffer in place.

| Function | What it does | Parameters and ranges |
|---|---|---|
| `AudioFX_Gain` | Louder or quieter | `gainDb` -120 to 120 |
| `AudioFX_Normalize` | Scales the loudest sample to a level; silence stays silence | `peakDb` -120 to 0, normally -1 |
| `AudioFX_NormalizeLoudness` | Brings the sound to a loudness as the ear hears it | `targetLufs` -70 to 0, normally -16; `maxPeakDb` -120 to 0, normally -1 |
| `AudioFX_Compress` | Reduces what is above a threshold, all channels alike | `AudioFXCompressorParams` |
| `AudioFX_Limit` | Turns the volume down around the peaks, so that nothing is above a ceiling | `AudioFXLimiterParams` |
| `AudioFX_Gate` | Turns the pauses down, all channels alike | `AudioFXGateParams` |
| `AudioFX_FadeIn`, `AudioFX_FadeOut` | A straight ramp from or to silence | `seconds` 0 or more |
| `AudioFX_LowPass`, `AudioFX_HighPass` | Keeps what is below or above a frequency, 12 dB per octave | `cutoffHz` above 0, `q` 0.05 to 100 |
| `AudioFX_BandPass` | Keeps the band around a frequency | `centreHz` above 0, `q` 0.05 to 100 |
| `AudioFX_LowShelf`, `AudioFX_HighShelf` | Bass or treble up or down | `cornerHz` above 0, `gainDb` -60 to 60 |
| `AudioFX_Equalize` | The parametric equaliser | a list of `AudioFXEqualizerBand` |
| `AudioFX_GraphicEqualizer` | The graphic equaliser | ten gains, -24 to 24 dB |
| `AudioFX_ReduceNoise` | Makes steady noise quieter: hiss, a fan, hum | a learnt `AudioFXNoiseProfile` or none, `AudioFXNoiseReductionParams` |
| `AudioFX_Delay` | Echo | `AudioFXDelayParams` |
| `AudioFX_Reverb` | The sound in a room | `AudioFXReverbParams` |
| `AudioFX_Tremolo` | The volume swings | `rateHz` above 0 to 100, `depth` 0 to 1 |
| `AudioFX_Flanger` | A copy with a sweeping delay mixed in | `rateHz` above 0 to 100, `depthMs` 0 to 50 |
| `AudioFX_Vibrato` | The pitch swings | `rateHz` above 0 to 100, `depthMs` 0 to 50 |
| `AudioFX_Saturation` | Rounds the waveform off, from warm to distorted; the peak stays | `drive` above 0 to 100 |
| `AudioFX_BitCrush` | Fewer bits and held samples, the sound of old samplers | `bits` 2 to 24, `downsample` 1 to 1000 |
| `AudioFX_ChangeSpeed` | Faster or slower like a tape, the pitch moves along | `factor` 0.0625 to 16 |
| `AudioFX_ChangeTempo` | Faster or slower, the pitch stays | `factor` 0.25 to 4 |
| `AudioFX_Reverse` | Back to front | |

A filter frequency above 49 % of the sample rate counts as 49 %: a 16 kHz
recording holds nothing above 8 kHz, and a filter tuned there would start to
swing by itself.

`AudioFX_ChangeSpeed` takes out the treble that no longer fits before it speeds a
sound up. Without that it comes back as tones that were never in the recording.

### Compressor, limiter, echo and reverb

These take a struct, so a call names only what it changes:

```cpp
AudioFX_Compress(buffer, { .thresholdDb = -24.0f, .ratio = 4.0f });
AudioFX_Compress(buffer, AudioFXCompressorParams::Music());

AudioFX_Limit(buffer);                                          // nothing above -1 dB
AudioFX_Limit(buffer, { .ceilingDb = -1.0f, .gainDb = 9.0f });   // and louder on the way

AudioFX_Delay(buffer, { .delayMs = 350.0f, .feedback = 0.45f, .mix = 0.5f });

AudioFXReverbParams room = AudioFXReverbParams::Hall();
room.tailSeconds = 3.0f;   // the hall fades out after the sound has ended
AudioFX_Reverb(buffer, room);
```

| Struct | Fields |
|---|---|
| `AudioFXCompressorParams` | `thresholdDb` (-24), `ratio` (4), `attackMs` (5), `releaseMs` (150), `makeupGainDb` (0), `autoMakeup` (on); presets `Vocal()`, `Music()` |
| `AudioFXLimiterParams` | `ceilingDb` (-1), `gainDb` (0), `lookaheadMs` (5), `releaseMs` (100) |
| `AudioFXDelayParams` | `delayMs` (350), `feedback` (0.45), `mix` (0.5), `tailSeconds` (0) |
| `AudioFXReverbParams` | `roomSize` (0.6), `mix` (0.35), `damping` (0.25), `tailSeconds` (0); presets `Room()`, `Hall()` |

Echo and reverb keep the length of the sound, so what still rings at its end is
cut off. `tailSeconds` adds that much time for it.

The limiter knows what is coming: the volume starts to go down `lookaheadMs`
before a peak and is there when it arrives, so no sample is above the ceiling and
none is cut off. It is the last step before a file is written, after everything
that made the sound louder. A sound that stays below the ceiling comes out bit
for bit as it went in. The wave a player rebuilds *between* two samples can still
rise a little above both; the ceiling of -1 dB leaves room for that, and
`AudioFX_MeasureLoudness` says how far it does (`truePeakDb`).

### Gate

A gate closes when there is nothing to hear: the breath between two sentences,
the hum of an amplifier between two notes, the room between two questions.

```cpp
AudioFX_Gate(buffer);                                               // below -45 dB is a pause
AudioFX_Gate(buffer, { .thresholdDb = -35.0f, .reductionDb = 12.0f });   // quieter, not silent
```

| `AudioFXGateParams` | Meaning |
|---|---|
| `thresholdDb` (-45) | A sample louder than this opens the gate, -120 to 0 |
| `reductionDb` (60) | How much quieter it is behind the closed gate, 0 to 120. 60 is silence for the ear; 10 to 20 leaves a little of the room, which sounds less cut |
| `attackMs` (5) | How long before a sound the gate starts to open, 0 to 1000 |
| `holdMs` (100) | How long it stays open after the sound, 0 to 10000. It bridges the short gaps inside a word |
| `releaseMs` (200) | How long it takes to close then, 0 to 10000 |
| `hysteresisDb` (6) | How far below the threshold counts as the end of the sound, 0 to 60, so that the gate does not flutter around it |

Like the limiter it knows what is coming. The gate is open when a sound begins,
so no word loses its beginning, and what is between two pauses comes out bit for
bit as it went in. That is the difference to the noise reduction, which works on
the noise under a voice too. To use both, reduce the noise first.

### Tempo and pitch

`AudioFX_ChangeSpeed` does what a tape does: twice as fast is an octave higher.
`AudioFX_ChangeTempo` changes the time alone, by the same factor:

```cpp
AudioFX_ChangeTempo(buffer, 1.25f);   // a lecture in four fifths of the time, the same voice
```

The two together change the pitch alone, since one takes back the time the other
needs:

```cpp
float up = std::pow(2.0f, 3.0f / 12.0f);   // three semitones
AudioFX_ChangeTempo(buffer, 1.0f / up);    // longer, at the same pitch
AudioFX_ChangeSpeed(buffer, up);           // as long as before, and higher
```

- What happens at a time `t` happens at `t / factor` afterwards, exact to the
  sample, so subtitles and cut marks can be moved along.
- Tones stay tones and beats stay beats: a click comes out as one click. All
  channels are treated alike, so every instrument stays in its place.
- The loudness stays, the peaks do not: the parts of the sound meet in another
  way. A track mastered up to full scale can be five decibels above it
  afterwards, so `AudioFX_Limit` belongs behind it before it is saved or played.
- The closer the factor is to 1, the better it sounds. The work is done in
  windows of 90 milliseconds, which is what it takes to tell the notes of a low
  chord apart. Where a voice changes faster than that, or two drum beats are
  closer together, a large change becomes audible as a slight echo.

### Equalisers

The parametric equaliser takes a list of bands. Each has a type, a frequency, a
gain and a width:

```cpp
std::vector<AudioFXEqualizerBand> bands = {
    { .type = AudioFXBandType::Notch, .frequencyHz = 50.0f, .q = 10.0f },        // the hum of the mains
    { .type = AudioFXBandType::LowShelf, .frequencyHz = 120.0f, .gainDb = -3.0f },
    { .frequencyHz = 3000.0f, .gainDb = 4.0f, .q = 1.5f },                       // a peak: clearer speech
    { .type = AudioFXBandType::HighShelf, .frequencyHz = 8000.0f, .gainDb = 2.0f } };
AudioFX_Equalize(buffer, bands);
```

| `AudioFXBandType` | What it does | Uses `gainDb` |
|---|---|---|
| `Peak` (the default) | Raises or lowers the surroundings of the frequency | yes |
| `LowShelf`, `HighShelf` | Raises or lowers everything below or above it | yes |
| `LowPass`, `HighPass` | Keeps what is below or above it | |
| `Notch` | Takes the frequency itself out | |

`frequencyHz` is above 0 (1000), `gainDb` -60 to 60 (0), `q` 0.05 to 100 (0.7071;
larger is narrower). The gains of bands that overlap add up. For the curve an
equaliser shows on the screen there is a function of its own, which needs no
sound:

```cpp
std::vector<float> frequencies, gainsDb;
for (float hz = 20.0f; hz < 20000.0f; hz *= 1.02f) frequencies.push_back(hz);
AudioFX_GetEqualizerCurve(bands, 44100, frequencies, gainsDb);   // one gain for each frequency
```

The graphic equaliser has ten bands an octave apart, 31 Hz to 16 kHz
(`AudioFXGraphicBandsHz`), and one gain for each:

```cpp
AudioFX_GraphicEqualizer(buffer, { 6, 6, 4, 0, -3, -3, 0, 3, 5, 6 });   // more bass, more treble
```

Every band gets the gain it says. That is not a matter of course: the filters of
neighbouring bands overlap, and ten sliders at 6 dB would give 12. The module
works out what each filter has to do for the sum to be right, and between two
equal sliders the curve stays within a few tenths of a decibel (at 6 dB). A band
the sample rate cannot hold - 8 and 16 kHz on a recording at 16 kHz - does
nothing.

### Loudness

`AudioFX_Normalize` looks at the highest sample, and two tracks with the same
peak can be far apart for the ear. Loudness is what the ear compares. It is
measured the way broadcasters and streaming services do it (ITU-R BS.1770-4,
EBU R 128):

```cpp
AudioFXLoudness loudness;
AudioFX_MeasureLoudness(buffer, loudness);
debugOutput << loudness.integratedLufs << " LUFS, range " << loudness.rangeLu
            << " LU, true peak " << loudness.truePeakDb << " dB" << std::endl;

AudioFX_NormalizeLoudness(buffer);                 // -16 LUFS, no peak above -1 dB
AudioFX_NormalizeLoudness(buffer, -23.0f, -1.0f);  // European broadcasting
```

| `AudioFXLoudness` | Meaning |
|---|---|
| `integratedLufs` | The whole sound, its pauses left out; -70 for silence |
| `maxShortTermLufs` | The loudest three seconds |
| `maxMomentaryLufs` | The loudest 0.4 seconds |
| `rangeLu` | How far quiet and loud passages are apart, 0 for a sound of less than three seconds |
| `truePeakDb` | The highest point of the wave, also between two samples; it can be above 0, -200 for silence |

Usual targets are -14 LUFS for music on streaming services, -16 for podcasts and
-23 (Europe) or -24 (North America) for broadcasting. `AudioFX_NormalizeLoudness`
only changes the volume. When the peaks leave no room for the target it stops at
`maxPeakDb`, and the sound remains quieter than asked. To get there all the
same, limit first and match afterwards:

```cpp
AudioFX_Limit(buffer, { .ceilingDb = -2.0f, .gainDb = 6.0f });   // takes the peaks down
AudioFX_NormalizeLoudness(buffer, -14.0f);
```

Every sample rate is measured alike. With four channels or more the order is that
of a WAV file: the ones at the side and behind count a little more, the low bass
channel (LFE) does not count.

### Noise reduction

Steady noise - hiss, a fan, the hum of a device - is found in the spectrum of the
sound and turned down there, while speech and music around it stay. When a
stretch of the recording holds nothing but the noise, let the module learn it:

```cpp
AudioFXNoiseProfile noise;
if (AudioFX_LearnNoise(buffer, 0.0f, 1.0f, noise))   // the first second is noise alone
    AudioFX_ReduceNoise(buffer, noise);

AudioFX_ReduceNoise(buffer, noise, { .reductionDb = 20.0f, .sensitivityDb = 3.0f });
```

Without such a stretch it looks for the noise by itself, in the quietest moments
of the sound:

```cpp
AudioFX_ReduceNoise(buffer);
```

| `AudioFXNoiseReductionParams` | Meaning |
|---|---|
| `reductionDb` (12) | How much quieter the noise becomes, 0 to 60. A little noise left sounds more natural than none; above 20 the difference is small and what is left can start to bubble |
| `sensitivityDb` (0) | -20 to 20. Higher takes the noise for louder than it is: more of it goes, and quiet detail of the sound with it |

- **Learning is the better way** whenever it is possible, and the only good one
  for music without pauses: a held chord is as steady as a hum. By itself the
  module is careful there and rather leaves noise in than takes music out.
- At least 0.1 seconds are needed to learn from, one second is good. A profile
  belongs to one sample rate; it works on any sound of that rate with the same
  number of channels, and a profile learnt from one channel fits any number.
- Noise that comes and goes - a passing car, a cough, clicks - is not steady and
  stays.
- The noise becomes quieter during pauses and speech alike, but where a voice is
  as quiet as the noise, the two cannot be told apart.

Measured on a text read by a computer voice, with noise added 20 dB below it:
the noise ends up 25 dB below it with a learnt profile and 23 dB without.

## Several effects in a row

A chain is set up once and runs on any number of buffers:

```cpp
AudioFXEffectChain chain;
chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_HighPass(b, 80.0f); });
chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_Compress(b); });
chain.AddEffect([](AudioFXBuffer& b) { return AudioFX_Normalize(b, -3.0f); });

AudioFXResult result = chain.Process(buffer);
if (!result) debugOutput << result.message << std::endl;   // "... effect 2 of 3: ..."
```

It is all or nothing: when one effect refuses, the buffer is left as it was
before the first. An effect of an application's own is a function of the same
form.

## Loading, saving and playing

`UltraCanvasAudioFXBridge.h` connects the module to the framework's sound:

| Function | What it does |
|---|---|
| `AudioFX_Load` | A sound file into a buffer: every audio type the build decodes |
| `AudioFX_Save` | A buffer into a file, in the format the name ends in |
| `AudioFX_FromAudio` | A `UCAudio` (from a file dialog, a recorder) into a buffer |
| `AudioFX_ToAudio` | A buffer into a `UCAudio` for a player; 16-bit unless another sample type is asked for |

An application lets the user choose the file through `UltraCanvasFileLoader` and
plays the result with the audio player element:

```cpp
UltraCanvasFileLoader::OpenAudio(FileDialogOptions(),
    [player](const FileLoadResult& result, std::shared_ptr<UCAudio> audio) {
        AudioFXBuffer buffer;
        if (!audio || !AudioFX_FromAudio(*audio, buffer)) return;
        AudioFX_Reverb(buffer, AudioFXReverbParams::Room());
        player->LoadFromAudio(AudioFX_ToAudio(buffer));
    });
```

## Drawing the waveform

`AudioFX_GetWaveform` sums the sound up in blocks - lowest, highest and mean
value of each - and the waveform element takes that as it is:

```cpp
AudioFXWaveformData envelope;
AudioFX_GetWaveform(buffer, envelope, 2000);   // at most 2000 blocks
waveformElement->SetFromAudioFX(envelope);
```

## Speed and threads

The functions keep nothing between calls, so different buffers can be processed
on different threads. One buffer belongs to one thread at a time.

On a 2.1 GHz server processor, one minute of stereo at 44.1 kHz takes between
0.01 seconds (gain) and 0.1 seconds (saturation, a speed of 1.5), the graphic
equaliser 0.2. Slowing down takes longer because more sound comes out: 0.3
seconds at a quarter of the speed. Measuring the loudness takes 0.1 seconds,
noise reduction 0.25 with a learnt profile and 0.4 without, another tempo 0.7.
An application that works on long tracks calls the effects from a background
thread.

## Building and linking

The module is the archive `uc-audiofx` under the public name `AudioFX`. The
shared core contains it, so an application links nothing extra. A command-line
tool without any user interface links `AudioFX` and includes
`AudioFX/AudioFX.h`; loading and saving files is then its own affair, since the
bridge belongs to the core. An application built on an installed UltraCanvas has
the target as `UltraCanvas::AudioFX`.

| Part | Where |
|---|---|
| Header | `UltraCanvas/include/AudioFX/AudioFX.h` |
| Code | `UltraCanvas/core/AudioFX/`; KissFFT in `UltraCanvas/libspecific/FFT/` |
| Bridge | `UltraCanvas/include/UltraCanvasAudioFXBridge.h`, `UltraCanvas/core/UltraCanvasAudioFXBridge.cpp` |
| Tests | `Tests/AudioFXTests.cpp`, `Tests/AudioFXBridgeTest.cpp` |
| Playground | the *Audio FX* page of the demo application |

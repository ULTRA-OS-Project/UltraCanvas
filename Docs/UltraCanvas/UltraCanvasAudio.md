# UltraCanvas Audio

<!-- doc-check: namespace MyApp { std::shared_ptr<UCAudio> DecodeDsf(const std::string& path); } std::shared_ptr<UCAudio> audio; std::string path; size_t NextBytes(uint8_t* out, size_t wanted); void PushAll(const float* samples, size_t frames); -->

Cross-platform audio **playback** and **recording** for UltraCanvas.

## Contents

- [Status](#status)
- [Format support](#format-support)
  - [AAC and M4A](#aac-and-m4a)
  - [The rarer formats (Linux)](#the-rarer-formats-linux)
  - [GStreamer in the Linux packages](#gstreamer-in-the-linux-packages)
- [Public API surface](#public-api-surface)
  - [Resource](#resource)
  - [File facts and tags — `UltraCanvasAudioFileInfo.h`](#file-facts-and-tags--ultracanvasaudiofileinfoh)
  - [Adding a codec](#adding-a-codec)
  - [Effects](#effects)
  - [Playback (non-visual)](#playback-non-visual)
  - [Recording (non-visual)](#recording-non-visual)
  - [Devices & permission](#devices--permission)
- [Visual elements](#visual-elements)
  - [`UltraCanvasAudioPlayerElement`](#ultracanvasaudioplayerelement)
  - [`UltraCanvasAudioRecorderElement`](#ultracanvasaudiorecorderelement)
  - [Following the theme](#following-the-theme)
- [Build](#build)
- [Architecture notes](#architecture-notes)

## Status

Implemented. `ULTRACANVAS_ENABLE_AUDIO=ON` (the default) builds the
**miniaudio** backend (single-header, MIT-0, vendored at
`libspecific/Audio/miniaudio.h`): device enumeration, playback and capture
streams, WAV/MP3/FLAC/AIFF decode and WAV encode. The optional system codec
libraries below extend the format matrix with FLAC/OGG/Opus/MP3 encoding and
OGG/Opus/AAC decoding, and the operating system's own decoder covers whatever is
left. With the option OFF a null backend keeps the API surface compiling
(see Build below).

## Format support

| Format | Load | Save | Provided by |
|---|---|---|---|
| WAV  | always | always | miniaudio (dr_wav) |
| MP3  | always | with **LAME** | miniaudio (dr_mp3) + libmp3lame |
| FLAC | always | with **libFLAC** | miniaudio (dr_flac) + libFLAC |
| OGG Vorbis (`ogg`, `oga`) | with **libvorbis** | with **libvorbis** | vorbisfile + vorbisenc |
| Opus | with **opusfile** | with **libopusenc** | opusfile + libopusenc |
| AIFF (`aiff`, `aif`, `aifc`) | always | never | miniaudio (dr_wav) |
| AAC in MPEG-4 (`m4a`, `m4b`), raw AAC (`aac`) | Windows, macOS, iOS, Android: always ¹; Linux: with GStreamer's AAC decoder (**gst-libav**, in the UltraCanvas package) ²; anywhere with **FAAD2** or **fdk-aac** | never | the system's decoder, or FAAD2 / fdk-aac |
| Apple Lossless (ALAC) in `m4a` | Windows, macOS, iOS; Linux: with **gst-libav** ² | never | the system's decoder |
| Windows Media Audio (`wma`) | Windows ¹; Linux: with **gst-libav** and **gst-plugins-ugly** | never | the system's decoder |
| Matroska audio (`mka`) | Windows 10 and later; Android; Linux: with GStreamer's Matroska plugin ² | never | the system's decoder |

¹ Windows Server and the N editions leave these decoders out until the Media
Feature Pack (or the Media Foundation feature) is installed.

² The UltraCanvas package for Linux and the UltraStore packages bring these
plug-ins, in `lib/gstreamer-1.0`; nothing has to be installed for them.

The system's decoder is Media Foundation on Windows, AudioToolbox on macOS and
iOS, MediaCodec on Android, GStreamer on Linux. It is **asked**, once, when the
first query needs the answer: a format it does not decode on this computer is not
on the list, so no dialog offers it. Asking can take a moment (on Linux it starts
GStreamer, which lists its plugins the first time on a computer: seconds), so
only a question about reading audio does it, never one about pictures, documents
or video, nor whether a file is a sound at all (`IsMediaFileOfKind`).

The matrix itself lives in the codec registry —
[UltraCanvasMediaCodecRegistry.md](UltraCanvasMediaCodecRegistry.md) — which is
also where an application registers a codec of its own, and where the media
viewer asks whether a file is audio at all. A format the registry recognises
but cannot decode is deliberately absent from the table above and present in
the registry, so a viewer classifies the file correctly and says what is
missing rather than treating it as something else.

"Always" means whenever the audio backend is compiled in. The optional codec
libraries are system packages detected via pkg-config at configure time
(`libflac-dev`, `libvorbis-dev` + `libogg-dev`, `libopusenc-dev`,
`libopusfile-dev`, `libmp3lame-dev`, `libfaad-dev` or `libfdk-aac-dev` on
Debian/Ubuntu); each one found unlocks its column independently. **The
authoritative answer at runtime** is the supported-format inventory — never
hardcode the matrix:

```cpp
auto audio = UltraCanvasSupportedFormats::GetByCategory(MediaFormatCategory::Audio);
for (const auto& f : audio) {
    // f.extension, f.canLoad, f.canSave, f.provider
}
```

`UltraCanvasFileLoader::OpenAudio` filters and the audio recorder's save
dialog both follow that inventory automatically. To map a file extension to
the enum used by the save APIs:

```cpp
AudioFormat fmt = AudioFormatFromExtension("flac");   // ".OGG", "oga", ... also fine
if (fmt == AudioFormat::Unknown) fmt = AudioFormat::WAV;
audio->SaveToFile(path, fmt);
```

### AAC and M4A

An `.m4a` is an MPEG-4 container, so playing one is two jobs. The container is
read in-tree by `libspecific/Audio/Mp4AudioDemux.{h,cpp}` — a dependency-free
ISO-BMFF walker that finds the audio track, its `esds` AudioSpecificConfig and
the per-sample byte ranges (`Tests/Mp4AudioDemuxTest.cpp` covers it). The AAC
bitstream itself needs a decoder, tried in this order:

1. **FAAD2** (`libfaad`) — AAC-LC and HE-AAC, fed raw access units.
2. **fdk-aac** — the alternative, used only when FAAD2 is absent.
3. **The system's decoder** (`libspecific/Audio/AudioSystemDecoder.h`), which
   reads the container as well and covers **ALAC** and, depending on the
   system, **WMA** and **MKA**:
   - Windows: Media Foundation (`AudioDecoderWindows.cpp`)
   - macOS, iOS: AudioToolbox (`AudioDecoderApple.cpp`)
   - Android: the NDK's `AMediaExtractor` and `AMediaCodec`
     (`AudioDecoderAndroid.cpp`)
   - Linux: GStreamer's `uridecodebin` over the installed plugins

The packages carry neither library, so the third route is the one that plays an
`.m4a` in them. On Windows, macOS, iOS and Android it is part of the system, and
adds no library and no licence; on Linux see the next section.

Where none of the three decodes AAC, M4A is not in the inventory, and
`UltraCanvasAudioPlayer::GetLastError()` says which codec the file turned out
to hold and what would decode it, rather than leaving a silent transport bar.
`Tests/AudioDecodeTest.cpp` holds the inventory to sample files of every format:
what is on it opens, what does not open is not on it.

> **Licensing:** FAAD2 is GPL-2.0 and fdk-aac carries the Fraunhofer FDK AAC
> license; linking either imposes its terms on the resulting binary. Neither is
> bundled and neither is required — see `THIRD_PARTY_LICENSES.md`. The system
> decoders (Media Foundation, AudioToolbox, and GStreamer, LGPL 2.1 and already
> a dependency of the video backend) change nothing about the framework's
> licensing.

### The rarer formats (Linux)

`.ac3`, `.eac3`, `.dts`, `.amr`, `.awb`, `.spx`, `.wv`, `.ape`, `.mpc`, `.tta`,
`.ra`, `.au` and tracker music (`.mod`, `.xm`, `.s3m`, `.it`) go to the system's
decoder first. `AudioCodecs::PlatformFormats()` is the one list of them; the codec
registry, and with it the viewer and the dialogs, are built from it. Each is in
the inventory where the installed GStreamer plugins decode it, which
`UltraCanvasMediaCodecRegistry` asks.

Where they do not, `LoadFromFile` fails and the player says what is missing:

```cpp
#include "UltraCanvasAudioPlayer.h"
using namespace UltraCanvas;

UltraCanvasAudioPlayer player;
if (!player.LoadFromFile("song.ape")) {
    // "No sound: this computer has no decoder for its format (Monkey's Audio).
    //  Installing gstreamer1.0-libav usually adds it."
    const std::string& why = player.GetLastError();
    // "Monkey's Audio"; empty when a missing decoder is not the reason
    const std::string& format = player.GetMissingFormat();
    // "gstreamer1.0-libav"; empty when no package is known to help
    const std::string& package = player.GetMissingPackage();
    (void)why; (void)format; (void)package;
}
```

A decoder installed while the program runs is found when a file is opened next.

### GStreamer in the Linux packages

A GStreamer plugin loads only into a GStreamer of its own version or a newer one.
A portable package brings the GStreamer it was built with, so on a newer
distribution none of the installed plugins fitted it - no `.m4a` and no video
played, with or without `gst-libav` - and on Fedora, Arch and openSUSE it did not
look in the folder they are in. The packages and the Linux SDK therefore carry the
matching plugins in `lib/gstreamer-1.0` (`scripts/gstreamer-plugins.sh`: playback,
the common containers and codecs, and gst-libav), and the core points GStreamer at
a `gstreamer-1.0` folder beside itself when it starts it
(`libspecific/Video/GStreamerStart.cpp`). No launcher and no variable is needed:

- The system's plugins are searched after the package's, where its GStreamer is
  of the same version: hardware decoders and further codecs then work too.
- `GST_PLUGIN_SYSTEM_PATH`, `GST_PLUGIN_SCANNER` and `GST_REGISTRY` (and their
  `_1_0` forms), where the user has set them, stay as they are.
- The plugin registry is kept in `~/.cache/ultracanvas/`, one per folder of
  plugins, apart from the system's.
- The variables GStreamer reads its folders from are there only while it starts. A
  program your application opens - a video player - finds its own codecs, not these.

An application you build and package yourself has the same choice. Built with the
SDK, it brings both: copy `lib/gstreamer-1.0` with the libraries, so that it stays
beside `libUltraCanvas.so`. Or it uses the system's GStreamer altogether: leave out
that folder and the GStreamer libraries (`libgst*`), and name `gst-libav` among the
package's dependencies (`gstreamer1.0-libav` on Debian and Ubuntu, `gst-libav` on
Arch, `gstreamer1-plugin-libav` on Fedora, `gstreamer-plugins-libav` on openSUSE).

Fragmented MP4 files (`moof`-based, no complete sample table in the `moov`) are
recognised and reported, not played.

Encoding details: FLAC keeps 16-bit sources bit-exact and writes wider/float
sources as 24-bit; Vorbis encodes VBR (quality 0.4); Opus is Ogg-encapsulated
and resamples internally (decode is always 48 kHz — Opus by design); MP3 is
VBR with a Xing header, mono/stereo only. `Tests/AudioCodecTests.cpp`
(`BUILD_TESTS=ON`) roundtrips every save-capable format.

## Public API surface

### Resource

`UltraCanvasAudio.h` — `UCAudio` holds decoded PCM + `AudioBufferInfo`. Mirrors
`UCImage`. Decoders are pluggable (`Plugins/Audio/`); WAV will be the built-in
default.

### File facts and tags — `UltraCanvasAudioFileInfo.h`

`ReadAudioFileInfo(path, info)` reads a sound file's facts and tags from its
headers - no decoder, no playback, the same answer on every platform; the
audio twin of `ReadVideoFileInfo` (`UltraCanvasVideo.md`). It reads MP3
(ID3v2.2 / 2.3 / 2.4 and ID3v1; the Xing / Info / VBRI header for a VBR
file's frame count, the LAME tag for the encoder and its delay and padding),
AAC in ADTS frames, FLAC (STREAMINFO, Vorbis comments, the picture), Ogg
Vorbis / Opus / FLAC (the length from the last page), WAVE and RF64 (fmt,
RIFF INFO, an ID3 chunk), AIFF / AIFF-C, MPEG-4 (through `ReadVideoFileInfo`,
plus the iTunes `ilst` tags and cover), Matroska audio (plus its `Tags`) and
ASF / WMA (file and stream properties, the content and extended content
descriptions), and returns `false` for anything else.

`AudioFileInfo` holds the format and codec (`"MPEG-1 Layer III"`, `"FLAC"`,
`"Opus"`, `"AAC LC"`, `"PCM"`, `"WMA 2"`), length, sample rate, channels,
the MP3 channel mode, bit depth (lossless and PCM), average bit rate and
whether it varies, and the encoder; the tags as `(label, value)` pairs in a
fixed order - Title, Artist, Album, Album artist, Track (`"3 of 12"`), Disc,
Date, Genre (an ID3 number named: `"(8)"` is `"Jazz"`), Composer ... Comment -
then any other tag under its own name; the cover's type, size in bytes and,
where the file states it, its pixel size; and the tag format (`"ID3v2.3 +
ID3v1"`, `"Vorbis comments"`, `"RIFF INFO"`, `"iTunes"`, `"Matroska"`,
`"ASF"`). Text in Latin-1 or UTF-16 comes back as UTF-8. Bookkeeping is
left out: iTunes' `iTunNORM` comments, `dc:`-style format fields, a
Matroska track's statistics. A fact the file does not state is 0 or empty.

```cpp
#include "UltraCanvasAudioFileInfo.h"
#include "UltraCanvasVideoFileInfo.h"   // the formatting helpers
using namespace UltraCanvas;

AudioFileInfo info;
if (ReadAudioFileInfo("song.flac", info)) {
    std::string line = info.Tag("Artist") + " - " + info.Tag("Title") + ", " +
                       FormatMediaDuration(info.duration) + ", " + info.codec + " " +
                       FormatSampleRate(info.sampleRate) + " " + DescribeAudioChannels(info.channels);
    // "The Artist - Song Title, 3:45, FLAC 44.1 kHz Stereo"
    for (const auto& [label, value] : info.tags) { /* "Album", "An Album" ... */ }
    bool hasCover = !info.coverArtType.empty();
    (void)line; (void)hasCover;
}
```

`UltraCanvasMediaViewer` uses it for a sound's Details panel and info bar.

### Adding a codec

`UCAudio::LoadFromFile` and `SaveToFile` fall through to the codec registry once
the built-in backend and codec libraries have declined a file, so an application
that brings its own decoder registers it and everything else follows — the
viewer's classification, the Filer's categories, the format inventory and the
open/save dialogs:

```cpp
MediaCodecRegistration codec;
codec.extension   = "dsf";
codec.description = "DSD audio";
codec.kind        = MediaCodecKind::Audio;
codec.canDecode   = true;
codec.provider    = "MyApp (libdsd)";
codec.decodeAudio = [](const std::string& p) { return MyApp::DecodeDsf(p); };
RegisterMediaCodec(codec);
```

See [UltraCanvasMediaCodecRegistry.md](UltraCanvasMediaCodecRegistry.md) for the
rest — encode callbacks, content probes for an ambiguous extension, and the
upgrade rules when two registrations claim the same format.

### Effects

What changes a decoded sound - volume, filters, echo, reverb, speed and more -
is the AudioFX module: `UltraCanvasAudioFXBridge.h` turns a `UCAudio` into a
buffer its effects work on (`AudioFX_FromAudio`) and back (`AudioFX_ToAudio`).
See `Docs/Modules/AudioFX/README.md`.

### Playback (non-visual)

`UltraCanvasAudioPlayer.h` — `UltraCanvasAudioPlayer`

```cpp
auto p = CreateAudioPlayerFromFile("song.ogg");
p->onPositionChanged = [](double s){ /* ... */ };
p->onEnded = []{ /* ... */ };
p->SetVolume(0.8f);
p->Play();
```

Transport: `Play / Pause / Stop / Seek(seconds)`.
Properties: `Volume`, `Mute`, `Loop`, `PlaybackRate`, `OutputDevice`.
Callbacks: `onLoaded`, `onPlaybackStateChanged`, `onPositionChanged`, `onEnded`,
`onError`.

#### Streaming sink (live audio)

A file or a `UCAudio` is played from a buffer that exists before `Play()`.
Live audio — the far end of a call, synthesised speech, a network stream —
does not exist up front, so the player also offers a **sink**: open it at the
stream's rate and channel count, then push interleaved float PCM as it is
produced. The device clock pulls from a bounded ring (`AudioFrameRing`,
`UltraCanvasAudioStreaming.h`); the caller keeps it topped up.

```cpp
auto p = CreateAudioPlayer();
AudioSinkConfig sink;
sink.sampleRate = 48000;
sink.channels = 1;
sink.bufferMs = 200;                      // ring capacity = the latency ceiling
p->OpenSink(sink);                        // opens the device and starts at once
p->onSinkUnderrun = []{ /* the ring ran dry; silence was played */ };

// From the decoder / network thread (one producer):
size_t queued = p->PushSinkFrames(pcm, frames);   // < frames: ring was full
if (p->GetSinkQueuedSeconds() > 0.12) { /* producer is ahead; slow down */ }

p->SetVolume(0.8f);                       // volume, mute and device apply as usual
p->CloseSink();                           // or Unload()
```

Sink API: `OpenSink(cfg)`, `IsSinkOpen()`, `PushSinkFrames(samples, frames)`
(also takes an `AudioLiveFrame` straight from the recorder),
`GetSinkQueuedFrames()`, `GetSinkQueuedSeconds()`, `ClearSink()`,
`CloseSink()`, `GetSinkUnderrunCount()`, `GetSinkDroppedFrames()`. While a
sink is open `Pause` / `Play` / `Stop` apply to it (`Stop` also empties the
ring), `Seek` returns false, `GetDuration()` is 0 and `GetPosition()` is the
seconds played. Frames pushed beyond `bufferMs` are dropped and counted, never
partially written, so latency cannot creep up; an underrun plays silence and
fires `onSinkUnderrun` once per episode, on the audio thread.

#### Decoding a stream (internet radio)

`UCAudioStreamDecoder` (`UltraCanvasAudio.h`) decodes MP3 while it is still
coming in, for audio without an end or a length. It pulls the bytes through a
function and gives interleaved float at the rate and channel count asked for,
ready for the sink:

```cpp
// On a worker thread; NextBytes waits for the network and returns 0 at the end.
auto decoder = UCAudioStreamDecoder::Open(
        [&](uint8_t* out, size_t wanted) { return NextBytes(out, wanted); }, 48000, 2);
if (!decoder) return;                     // no MP3
std::vector<float> samples(1024 * 2);
while (size_t frames = decoder->ReadFrames(samples.data(), 1024)) {
    PushAll(samples.data(), frames);      // PushSinkFrames until all are taken
}
```

`Open` returns null when the stream is no MP3, ends at once, or the build has
no audio. `Open` and `ReadFrames` wait as long as the function does, so the
function must return 0 when the listening ends. The decoder holds about 16 KB
of the stream before the first sample, which is a second of a 128 kbit/s
station. UltraDesktop's radio (`Apps/UltraDesktop/ui/UltraDesktopRadio.cpp`) is
the full example, with the buffering, gaps and titles.

### Recording (non-visual)

`UltraCanvasAudioRecorder.h` — `UltraCanvasAudioRecorder`

```cpp
AudioCaptureConfig cfg;
cfg.sampleRate = 44100;
cfg.channels = 1;
cfg.maxDurationMs = 30000;

auto r = CreateAudioRecorderWithConfig(cfg);
r->onLevelChanged = [](float peak, float rms){ /* update VU */ };
r->Open();
r->Start();
// ...later
r->Stop();
auto buffer = r->TakeBuffer();          // shared_ptr<UCAudio>
r->SaveToFile("clip.wav");              // or persist directly
```

Transport: `Open / Start / Pause / Resume / Stop / Close`.
Output: `TakeBuffer() -> UCAudio`, `SaveToFile(path, format)`, `Discard()`.
Callbacks: `onRecordingStateChanged`, `onLevelChanged(peak, rms)`,
`onLiveFrame(frame)`, `onSilenceDetected`, `onClipping`,
`onMaxDurationReached`, `onError`, `onPermissionChanged`.

#### The computer's own sound

`AudioCaptureConfig::source` says what is recorded: a microphone
(`AudioCaptureSource::Microphone`, the default) or what the computer plays
(`AudioCaptureSource::SystemOutput`), every program together, as the default
output plays it - a screen recording's sound:

```cpp
if (UltraCanvasAudioDevices::CanCaptureSystemOutput()) {
    AudioCaptureConfig cfg;
    cfg.source = AudioCaptureSource::SystemOutput;
    cfg.sampleRate = 48000;
    cfg.channels = 2;
    cfg.mode = AudioCaptureMode::Live;
    auto r = CreateAudioRecorderWithConfig(cfg);
    r->onLiveFrame = [](const AudioLiveFrame& f) { /* mix, encode */ };
    r->Open();
    r->Start();
}
```

`CanCaptureSystemOutput()` is true on Windows (WASAPI loopback) and on Linux
with PulseAudio or PipeWire's PulseAudio service (the default output's monitor),
false on macOS and where no sound server runs. `deviceId` is not read, and the
microphone permission is not asked for. Nothing may arrive while nothing plays
(Windows), so a program that needs a continuous track fills in the silence
itself, as UltraSnip's `SoundMixer` does.

#### Live frames and live capture mode

`onLiveFrame` delivers every captured frame as it arrives, in either mode —
a live waveform, an on-the-fly encoder, a call. (It replaces the earlier
`onBufferAvailable`, which only fired for 32-bit float capture and handed
over raw backend bytes; `onLiveFrame` converts any sample type and applies
gain and mute.) `AudioCaptureMode::Record` (the default) also accumulates
for `TakeBuffer()` and `SaveToFile()`. A call, a speech recogniser or a
streaming encoder wants nothing kept, so memory stays flat however long the
session runs: that is `AudioCaptureMode::Live`, where `onLiveFrame` is the
only output:

```cpp
AudioCaptureConfig cfg;
cfg.sampleRate = 48000;
cfg.channels = 1;
cfg.mode = AudioCaptureMode::Live;
cfg.liveFrameMs = 10;                     // Opus / WebRTC frame; 20 for most speech engines

auto r = CreateAudioRecorderWithConfig(cfg);
r->onLiveFrame = [&](const AudioLiveFrame& f) {
    // Audio thread. f.samples: f.frameCount * f.channels floats in [-1, 1],
    // gain and mute applied, valid until this call returns.
    encoder.Encode(f.samples, f.frameCount);          // or player->PushSinkFrames(f)
};
r->Open();
r->Start();
// ... Stop() flushes the partial last frame, zero-padded.
```

`liveFrameMs > 0` repacketises the backend's chunks (whatever period the
device uses) into frames of exactly that duration through
`AudioFramePacketizer`; `0` passes each backend chunk through as one frame.
`AudioLiveFrame::firstFrameIndex` counts frames since `Start()`, which is the
timestamp a codec or a jitter buffer needs. Level metering, `onClipping`,
`onSilenceDetected`, `maxDurationMs` and `onLiveFrame` work in both modes;
`TakeBuffer()` returns an empty buffer in Live mode.

### Devices & permission

`UltraCanvasAudioDevices.h` — static helpers:

```cpp
auto inputs = UltraCanvasAudioDevices::ListInputDevices();
auto def    = UltraCanvasAudioDevices::GetDefaultOutputDevice();
if (UltraCanvasAudioDevices::GetMicrophonePermission() != MicrophonePermission::Granted) {
    UltraCanvasAudioDevices::RequestMicrophonePermission([](bool granted){ /* ... */ });
}
```

Permission states `Undetermined / Granted / Denied / Restricted` cover the
macOS/Windows OS-prompt flow; Linux always reports `Granted`.

A device's `id` is `in:` or `out:` followed by what the system's own sound
API calls the device (a PulseAudio source or sink, a WASAPI endpoint, a Core
Audio UID, an ALSA device), so it is the same after a restart and whatever
else is plugged in: keep it in a settings file, with the `name` for showing
a device that is unplugged. Hand it to the player or the recorder to use
that device instead of the system's default:

```cpp
UltraCanvasAudioPlayer player;
for (const AudioDeviceInfo& device : UltraCanvasAudioDevices::ListOutputDevices())
    if (device.name == "USB headset") player.SetOutputDevice(device.id);
player.LoadFromFile("ring.wav");
if (!player.Play()) {
    // The device is not there (any more): the system's default instead.
    player.SetOutputDevice("");
    player.Play();
}

AudioCaptureConfig capture;
capture.deviceId = UltraCanvasAudioDevices::ListInputDevices().front().id;
UltraCanvasAudioRecorder recorder(capture);
```

`""` opens the system's default device. A device that is named and is not
there opens nothing - `Play`, `OpenSink` and the recorder's `Open` answer
false - so the caller decides what to fall back to. (Before 0.9.785 the id
was the device's place in the list and no stream read it: every stream
opened the default.)

## Visual elements

### `UltraCanvasAudioPlayerElement`

Composite based on existing primitives (`UltraCanvasButton`, `UltraCanvasSlider`,
`UltraCanvasLabel`). Default layout:

```
[▶] [■]  ▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭▭  0:32 / 3:21   [🔊 ━●━━]
```

Style flags via `AudioPlayerStyle`: `showVolumeSlider`, `showTimeLabels`,
`showLoopButton`, `showWaveform`, `compact`.

When a file does not open, the reason (`GetLastError()`) stands in place of the
controls until the next load or `Unload()` - except in the `compact` style, which
has no room for it. If a package brings the missing decoder and UltraDrivers is
installed (Linux), an *Install* button beside it opens that program's Audio page;
`OffersInstall()` says whether it is there. A bar too small for the whole reason
says it in a few words - "No decoder for Monkey's Audio", "This file cannot be
played." - and has the whole in its tooltip; a tiny one cuts those short with an
ellipsis. `GetFailureText()` is what the bar says at its present size.

The row adapts to the width it is given (e.g. the UltraFiler preview pane can
go down to ~260px): when the fixed-size controls would overflow, the volume
slider is hidden first, then the time label — the mute button stays so the
sound can still be silenced, and the seek bar always keeps a usable length
instead of being squeezed out or clipping controls at the right edge. The
style flags remain the upper bound: a control disabled by style never
reappears, and everything hidden for width returns as soon as the element is
wide enough again.

Factories: `CreateAudioPlayer`, `CreateAudioPlayerFromFile`,
`CreateCompactAudioPlayer`.

### `UltraCanvasAudioRecorderElement`

```
[●REC] [⏸] 00:42  ▮▮▮▮▮▮▮░░░░░░░  [Mic ▾] [Save] [Discard]
```

Style flags via `AudioRecorderStyle`: `showDeviceSelect`, `showGainSlider`,
`showWaveform`, `showElapsedTime`, `showSaveDiscard`, `showEmbeddedPlayer`,
`compact`.

When `showEmbeddedPlayer` is enabled, an `UltraCanvasAudioPlayerElement` is
mounted below the recorder and fed the just-captured `UCAudio` after `Stop()` —
useful for "record → review → save" flows.

Factories: `CreateAudioRecorder`, `CreateCompactAudioRecorder`,
`CreateAudioRecorderWithPlayback`.

### Following the theme

`AudioPlayerStyle::FromTheme` and `AudioRecorderStyle::FromTheme` put the
framework theme's roles (`UltraCanvasTheme.md`) over a base style's shape
and flags: the panel bar with a hairline, the pressed fill for the track
and the accent for its fill, the raised surface with the control border for
the knob, ink, the icons in muted ink and the accent hovered; danger for the
record button (its pulse keeps its red unless the theme names
`audio-recorder.pulse`), the pressed fill behind the level meter whose
green, amber and red keep their meaning, faint ink disabled. Under the
theme policy a new bar follows the theme by itself (`ApplyTheme`); a
`SetStyle` by hand stops that, `SetFollowTheme(true)` after it keeps both.

```cpp
auto bar = std::make_shared<UltraCanvasAudioPlayerElement>("player", 0, 0, 480, 48);
AudioPlayerStyle compact = bar->GetStyle();
compact.compact = true;
bar->SetStyle(AudioPlayerStyle::FromTheme(UltraCanvasTheme::Current(), compact));
bar->SetFollowTheme(true);
AudioRecorderStyle recorder = AudioRecorderStyle::FromTheme();   // the current theme over the default shape
```

## Build

```
cmake -DULTRACANVAS_ENABLE_AUDIO=ON ..            # default ON
```

With the option OFF (or no backend linked), `UltraCanvasAudioDevices::IsAvailable()`
returns `false` and all calls succeed-but-do-nothing — apps that use audio
optionally can compile and run on backend-less systems.

Optional codec packages (each detected independently at configure time):

```
# Debian/Ubuntu
sudo apt install libflac-dev libvorbis-dev libogg-dev \
                 libopus-dev libopusfile-dev libopusenc-dev libmp3lame-dev
# macOS
brew install flac libvorbis opus opusfile libopusenc lame
```

The Android and iOS sysroots carry libvorbis, opusfile and libopusenc (the
`vcpkg.json` under `UltraCanvas/OS/Android/packaging` and
`UltraCanvas/OS/iOS/packaging`): the phones open and save Ogg Vorbis and Opus.

AAC needs nothing on Windows, macOS, iOS and Android. On Linux it takes the GStreamer
plugins at run time - on the computer the app runs on, not the one that builds
it:

```
# Debian/Ubuntu - M4A, and ALAC with it (WMA: gstreamer1.0-plugins-ugly as well)
sudo apt install gstreamer1.0-plugins-good gstreamer1.0-libav
```

or, because of their licensing (see above) only by choice, one of these at
build time:

```
# Debian/Ubuntu - FAAD2 (GPL-2.0) or fdk-aac (Fraunhofer FDK AAC license)
sudo apt install libfaad-dev
sudo apt install libfdk-aac-dev
```

The configure log says which routes there are — `Audio codec: AAC/M4A decode
(FAAD2 …)`, `(fdk-aac …)`, `Audio codec: system decoder (Media Foundation)`,
`(AudioToolbox)`, `(MediaCodec)`, `(GStreamer …)`, or `Audio codec: AAC/M4A decode unavailable`.

## Architecture notes

- Backend is selected via the `IAudioBackend` interface
  (`libspecific/Audio/IAudioBackend.h`). One real implementation per supported
  platform/library; the null stub ships unconditionally as a fallback.
- Backend audio callbacks fire on the backend's audio thread.
  `UltraCanvasAudioPlayer` documents its `onPositionChanged` / `onEnded` /
  state-change callbacks as audio-thread calls; `UltraCanvasAudioPlayerElement`
  marshals all of its UI work back to the UI thread via
  `UltraCanvasApplicationBase::PostToUIThread`, so consumers of the element
  never see a cross-thread callback. Direct users of the player must marshal
  themselves before touching UI.
- End of stream: when a non-looping source plays out, the player emits
  `onEnded` (once), reports `Stopped`, and feeds silence to the still-open
  device until the next transport call (`Play` restarts from the beginning);
  the element additionally stops the device. Earlier the device kept pulling
  frames past the end and the track audibly restarted from 0:00 while the
  state said `Stopped`.
- Live audio: `UltraCanvasAudioStreaming.h` is header-only and backend-free.
  `AudioFrameRing` is a wait-free single-producer / single-consumer ring of
  interleaved float frames (the sink's queue); `AudioFramePacketizer` turns
  arbitrary backend chunks into fixed-duration frames (the recorder's live
  mode); `AudioLiveFrame` is the block both pass around. A call stack or a
  codec can use them without a device, and `Tests/AudioStreamingTest.cpp`
  does.
- A device delivers from a thread of its own, and may do so before the
  recorder's `Start` has returned: set `onLiveFrame` and the other callbacks
  before `Start`, as they may be called at once
  (`Tests/AudioRecorderStartTest.cpp`).
- Decoders/encoders beyond miniaudio's built-ins live in
  `libspecific/Audio/AudioCodecsExtra.cpp`, compile-gated on the
  `ULTRACANVAS_HAS_*` defines set by CMake codec detection. The backend
  delegates `EncodeFile` (non-WAV) and undecodable files to it.

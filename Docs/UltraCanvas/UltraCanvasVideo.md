# UltraCanvas Video

<!-- doc-check: namespace MyApp { std::unique_ptr<IVideoDecodeSession> OpenIvf(const std::string& source, const VideoDecodeOptions& opts); } -->

Cross-platform video **playback** and **recording** for UltraCanvas. Mirrors the
three-layer design of UltraCanvas Audio: a frame resource, non-visual engines,
and composite UI elements, all behind a pluggable platform backend.

## Contents

- [Status](#status)
- [Architecture](#architecture)
- [Public API surface](#public-api-surface)
  - [Frame resource — `UltraCanvasVideo.h`](#frame-resource--ultracanvasvideoh)
  - [Playback (non-visual) — `UltraCanvasVideoPlayer.h`](#playback-non-visual--ultracanvasvideoplayerh)
  - [File facts — `UltraCanvasVideoFileInfo.h`](#file-facts--ultracanvasvideofileinfoh)
  - [Thumbnails / poster frames — `UltraCanvasVideoThumbnail.h`](#thumbnails--poster-frames--ultracanvasvideothumbnailh)
  - [Recording (non-visual) — `UltraCanvasVideoRecorder.h`](#recording-non-visual--ultracanvasvideorecorderh)
  - [UI elements](#ui-elements)
  - [Devices — `UltraCanvasVideoDevices.h`](#devices--ultracanvasvideodevicesh)
- [Following the theme](#following-the-theme)
- [Adding a container or codec](#adding-a-container-or-codec)
- [Build](#build)
- [Notes / follow-ups](#notes--follow-ups)

## Status

API + UI implemented. The default build compiles a **null backend** so app code
links and runs unchanged (`UltraCanvasVideoDevices::IsAvailable()` returns
`false`). When `ULTRACANVAS_ENABLE_VIDEO=ON` *and* a platform media framework is
detected at configure time, the real backend is compiled in and replaces it.

| Platform | Native backend | Playback | Recording |
|----------|----------------|----------|-----------|
| Linux    | **GStreamer** (V4L2 cameras / VA-API decode) | video + audio | video + audio |
| Windows  | **Media Foundation** (Media Session + sample-grabber + SAR; aggregate-source SourceReader → SinkWriter) | video + audio | video + audio |
| macOS    | **AVFoundation** (AVPlayer; AVCaptureSession) | video + audio | video + audio |

The backend is selected by platform at configure time. On Linux it is detected
via `pkg-config` (`gstreamer-1.0`, `-app-1.0`, `-video-1.0`, `-pbutils-1.0`); if
the dev packages are absent the null backend is used and a CMake status message
says so. On Windows and macOS the system frameworks are always present, so the
native backend is always compiled in when `ULTRACANVAS_ENABLE_VIDEO=ON`.

## Architecture

```
UCVideoFrame  (UltraCanvasVideo.h)          packed BGRA frame + metadata
   ▲
UltraCanvasVideoPlayer  / UltraCanvasVideoRecorder      non-visual engines
   ▲                          ▲
UltraCanvasVideoPlayerElement / ...RecorderElement      UI controls
   ▲
IVideoBackend (libspecific/Video/)          OpenDecoder / OpenCapture / cameras
   └─ VideoBackendGStreamer.cpp · VideoBackendNull.cpp
```

Frame flow: the backend decodes/captures on its own thread and hands `UCVideoFrame`s
up through session callbacks; the engine caches the latest frame behind a mutex.
Each UI element runs a periodic **main-thread timer** (`Application::StartTimer`,
~30 fps) that pulls the latest frame, uploads it into a Cairo `UCPixmap`, and
calls `RequestRedraw()`. Audio (for playback) is handled by the backend's own
audio sink, so A/V sync is automatic.

## Public API surface

### Frame resource — `UltraCanvasVideo.h`

`UCVideoFrame` holds one decoded frame as packed 32-bit pixels (BGRA from the
GStreamer path, which matches Cairo's `ARGB32` byte layout) plus `VideoFrameInfo`.
`VideoStreamInfo` carries width/height/fps/duration/codec.

### Playback (non-visual) — `UltraCanvasVideoPlayer.h`

```cpp
auto p = std::make_shared<UltraCanvasVideoPlayer>();
p->LoadFromFile("clip.mp4");
p->onEnded = []{ /* ... */ };
p->Play();
// UI thread, each tick:
if (auto f = p->GetCurrentFrame()) { /* upload f to a pixmap */ }
```

`LoadFromFile` returns false - with the reason in `GetLastError()` and
`onError`, the state `Error` and nothing loaded - for no path, a file that does
not exist, a folder, or an empty or unreadable file, before any backend or
registered codec sees it. True means the file was handed to the backend; a
damaged file is still accepted then and reported later through `onError`,
when the backend finds out (it opens a source asynchronously). Before
2026-11 an empty file "loaded" too, and the caller showed a player that never
played.

**No decoder.** Whether a clip can be shown depends on the computer too: on
Linux the decoders are GStreamer plug-ins, and a system without `gst-libav` has
none for H.264 and AAC; Windows has H.265, VP9 and AV1 from its Store.
`GetMissingDecoders()` lists the tracks nothing here decodes, each with its
format and what usually adds the decoder, and `DescribeMissingVideoDecoders`
says it in a sentence. It is known a moment after the clip was loaded. Where
the other track still plays there is no error - a sound without its picture
plays on, so ask for the list; where nothing is left to play, `onError` and
`GetLastError()` carry that sentence.

```cpp
auto player = std::make_shared<UltraCanvasVideoPlayer>();
player->LoadFromFile("clip.mp4");
// a moment later:
for (const MissingVideoDecoder& one : player->GetMissingDecoders()) {
    // one.sound, one.format ("H.264"), one.broughtBy ("gstreamer1.0-libav")
}
const std::string why = DescribeMissingVideoDecoders(player->GetMissingDecoders());
```

On Linux the file type may be what is missing, and it has a package of its own:
MP4, Matroska and AVI are read by GStreamer's plugins-good, `.wmv` by
plugins-ugly, `.ts` and `.mpg` by plugins-bad (AV1 too), most formats inside
them by libav. `broughtBy` names the one that helps, from the list in
`libspecific/Video/GStreamerPackages.cpp`. It is empty where none is known to:
the format is in no set, the set is installed already, or the program is a
package that brought its own GStreamer and cannot load the system's codecs.

`CheckMediaFormats()` asks the same about the computer instead of a clip: each
kind of video and sound file people have, the file endings, and the decoders
missing for it (none: it plays). It may take a second the first time, so call it on a worker
thread. It is what Apps/UltraDrivers shows, and is empty where the system cannot
be asked - everywhere but Linux.

```cpp
for (const MediaFormatSupport& kind : CheckMediaFormats()) {
    // kind.name ("Windows Media"), kind.files (".wmv, .asf"), kind.sound, kind.missing
}
```

Linux reports both tracks; Windows the picture's, where the clip has a sound
(without one it does not open). macOS, iOS and Android name no format: a clip
they cannot play ends in `onError` with the system's own reason.

Transport: `Play / Pause / Stop / Seek(seconds)`.
Properties: `Volume`, `Mute`, `Loop`, `PlaybackRate`.
Frame access: `GetCurrentFrame()` (thread-safe).
Callbacks: `onLoaded`, `onPlaybackStateChanged`, `onFrameReady`,
`onPositionChanged`, `onEnded`, `onError`.

`Unload()`, loading another source and destroying the player wait for a frame
callback that is running, and none comes after them. So a callback must not
wait for the thread that closes the player, and must not close it itself.
The same holds for `onEnded`: it comes on whichever thread the decoder reports
on, and loading the next clip in it is closing the player. The UI element's
`onEnded` is the one to do that in.

### File facts — `UltraCanvasVideoFileInfo.h`

`ReadVideoFileInfo(path, info)` reads a clip's technical facts from its
container headers - no decoder, no playback, the same answer on every
platform (the backend's `VideoStreamInfo` depends on the backend: Media
Foundation fills only the size and the duration). It reads ISO base media
(MP4, M4V, MOV, 3GP, fragmented MP4 included), Matroska / WebM and AVI, and
returns `false` for anything else. `VideoFileInfo` holds the container and
brand, duration, overall bit rate; the first video track's codec and profile
(`"High, level 4.1"`, `"Main 10, level 5.1"`), coded and display size, frame
rate, frame count, bit rate, bit depth and clockwise rotation; the first
sound track's codec (`"AAC LC"`, `"HE-AAC"`, `"Opus"`, `"AC-3"`), sample
rate, channels, bit depth (PCM), bit rate and language; the track counts;
and the file's title, encoder and creation time. A fact the file does not
state is 0 or empty.

```cpp
#include "UltraCanvasVideoFileInfo.h"
using namespace UltraCanvas;

VideoFileInfo info;
if (ReadVideoFileInfo("clip.mp4", info) && info.hasVideo) {
    std::string line = std::to_string(info.width) + " x " + std::to_string(info.height) +
                       ", " + FormatFrameRate(info.frameRate) + " fps, " + info.videoCodec;
    if (info.hasAudio)
        line += ", " + info.audioCodec + " " + FormatSampleRate(info.sampleRate) +
                " " + DescribeAudioChannels(info.channels);
    // "1920 x 1080, 29.97 fps, H.264, AAC LC 48 kHz Stereo"
}
```

The formatting helpers beside it - `FormatBitRate` (`"1.68 Mb/s"`),
`FormatFrameRate`, `FormatSampleRate`, `DescribeAspectRatio` (`"16:9"`),
`DescribeAudioChannels` (`"5.1"`), `FormatMediaDuration` (`"1:02:03"`) - are
dot-decimal whatever the locale. `UltraCanvasMediaViewer` uses it for a
video's Details panel and status bar, falling back on the player's
`VideoStreamInfo` for a container it does not read (WMV, MPEG-TS).

#### A damaged MP4

An MP4 / MOV that no player opens is nearly always one whose movie header -
the `moov` box, the index of every frame and sound - is missing or out of
reach. `VideoFileInfo::damage` says which (`VideoFileDamage`):

| Value | What happened | Repairable |
|---|---|---|
| `Intact` | nothing found wrong | - |
| `CutShort` | a box runs past the end of the file (`missingBytes`): a download or a copy stopped | only with `hasMovieHeader`: what arrived is rewrapped (VideoFX) |
| `UnfinishedRecording` | an mdat sized 0 ("to the end") and no moov: the recorder was stopped before it wrote its index | no |
| `NoMovieHeader` | no moov anywhere | no |
| `MovieHeaderUnreachable` | a moov is in the file, but a box before it has the wrong size, so players never reach it | yes, in place: `RepairVideoFileStructure` |

`boxes` lists the top-level boxes as their headers lay them out (`type`,
`offset`, `size`, `toEnd`), `hasMovieHeader` says whether a moov was read,
and `DescribeVideoFileDamage(info)` says what is wrong in plain words with
what to do about it - the media viewer's Details show it under *File
structure*. A movie header out of reach is found by a bounded search of the
last 32 MB and the first 8 MB, and read, so its tracks are listed too.

`RepairVideoFileStructure(source, target, error)` writes a copy with the
size of the box that hides the moov corrected - plain file I/O, no decoder:
not a byte of picture or sound moves, since a sample's place is its absolute
offset. A file whose moov is there but whose data is cut short, or whose
sample table is damaged, needs its packets copied into a new file instead:
that is `UltraCanvasFileLoader::RepairVideoFile`, which tries both
([FileLoader](../Modules/FileLoader/README.md#a-damaged-video-repaired)).
FFmpeg cannot rebuild a moov that is not in the file at all - neither can
anything else without a good recording made the same way to model it on.

```cpp
#include "UltraCanvasVideoFileInfo.h"
using namespace UltraCanvas;

VideoFileInfo info;
if (ReadVideoFileInfo("recording.mp4", info) && info.damage != VideoFileDamage::Intact) {
    std::string why = DescribeVideoFileDamage(info);
    std::string error;
    if (CanRepairVideoFileStructure(info))
        RepairVideoFileStructure("recording.mp4", "recording (repaired).mp4", error);
}
```

### Thumbnails / poster frames — `UltraCanvasVideoThumbnail.h`

One-call extraction of a single representative frame from a video file or URL —
for gallery covers (`UltraCanvasAlbum`), list previews, or a "poster" shown
before playback starts.

```cpp
#include "UltraCanvasVideoThumbnail.h"

VideoThumbnailRequest req;
req.timeSeconds = 3.0;   // grab at 3s; omit / set < 0 for an automatic position
req.maxWidth    = 320;   // optional: downscale to fit within 320x240,
req.maxHeight   = 240;   //   preserving aspect ratio

// (a) as a raw decoded frame
if (auto frame = CaptureVideoThumbnail("clip.mp4", req)) { /* upload / inspect */ }

// (b) as a ready-to-draw pixmap
auto pm = CaptureVideoThumbnailPixmap("clip.mp4", req);

// (c) straight to a file on disk — handy for Album thumbnailPath.
//     The encoder follows the extension: ".qoi" -> QOI, else PNG.
SaveVideoThumbnail("clip.mp4", "clip_thumb.png", req);
SaveVideoThumbnail("clip.mp4", "clip_thumb.qoi", req);   // QOI
```

All three are **synchronous** (they open the source and decode one frame, which
can take up to a few seconds), so call them off the UI thread. They are safe
no-ops returning null / `false` when no real backend is compiled in or the
source can't be decoded.

Under the hood the engine prefers the backend's dedicated single-frame grab
(`IVideoBackend::GrabThumbnail` — implemented on Linux/GStreamer as a throwaway
`uridecodebin` pipeline that prerolls to PAUSED, seeks accurately and pulls the
preroll sample, never touching audio). Backends that don't implement it fall
back to a generic decode-session path (open with
`VideoDecodeOptions::disableAudio` → seek → capture first frame), so a
thumbnail is produced wherever decoding works.

Either way the grab is **silent**: the audio track is left out of the decode
session entirely rather than muted after the fact, so a folder of clips being
thumbnailed never leaks a burst of sound. Backends honour `disableAudio` by
not building the audio branch at all (GStreamer clears `GST_PLAY_FLAG_AUDIO`,
Media Foundation leaves the audio stream out of the topology); on backends
where the audio path cannot be dropped it degrades to a hard mute applied
before playback starts. A mute requested before a renderer exists is replayed
once it does, so it can never be lost.

`SaveVideoThumbnail` picks its encoder from the output extension — `.qoi`
writes QOI, anything else writes PNG. Both are always available (PNG via Cairo,
QOI via the bundled encoder) and need no libvips.

Feeding an album:

```cpp
SaveVideoThumbnail("clip.mp4", "covers/clip.png", { /*auto time*/ });

AlbumItem item;
item.mediaType     = AlbumMediaType::Video;
item.mediaPath     = "clip.mp4";
item.thumbnailPath = "covers/clip.png";   // the generated poster frame
album->AddItem(item);
```

### Recording (non-visual) — `UltraCanvasVideoRecorder.h`

```cpp
VideoCaptureConfig cfg;
cfg.outputPath = "out.mp4";
cfg.codec = VideoCodec::H264;
auto r = std::make_shared<UltraCanvasVideoRecorder>(cfg);
r->Open();    // starts the live preview
r->Start();   // begins muxing to outputPath
// ...
r->Stop();    // finalizes the file
```

`Close()` and destroying the recorder wait for a callback that is running, and
none comes after them. So a callback must not wait for the thread that closes
the camera. On macOS and iOS the file is finished a moment after `Stop()`, and
`onSaved` says when: closed before that, the recorder does not say it any more.

`Open` starts a preview-only pipeline; `Start/Pause/Resume/Stop` gate a valved
record branch so the file contains only footage between `Start()` and `Stop()`.
Preview frames: `GetPreviewFrame()`.
Callbacks: `onRecordingStateChanged`, `onPreviewFrame`, `onSaved`,
`onMaxDurationReached`, `onError`, `onPermissionChanged`. A camera that fails
while `Open` runs is reported once, by `Open` on its caller's thread.

**Light and zoom.** A phone's camera has a light beside it and can zoom; the
open camera says what it has, and both are in the preview and in a recording:

| Call | |
|---|---|
| `HasTorch()` | whether there is a light; false while no camera is open |
| `SetTorch(on)`, `IsTorchOn()` | on or off |
| `GetMaxZoom()` | how far it zooms; 1.0: not at all |
| `SetZoom(factor)`, `GetZoom()` | 1.0 is all the lens sees; a factor is brought into 1.0 .. `GetMaxZoom()` |

They are Android's and iOS's (the light also a Mac's, where its camera has
one); on Windows and Linux a camera has neither light nor zoom here. Each
`Open` starts with the light off and at 1.0, and `Close` puts the light out.
Call them on the UI thread.

```cpp
auto camera = std::make_shared<UltraCanvasVideoRecorder>();
if (camera->Open()) {
    if (camera->HasTorch()) camera->SetTorch(true);
    if (camera->GetMaxZoom() >= 2.0) camera->SetZoom(2.0);
}
```

### UI elements

`UltraCanvasVideoPlayerElement` — video surface with an auto-hiding overlay
transport bar: play/pause, seek, mute, volume, time labels.
`ShowOpenDialog()` opens the native file picker. `VideoPlayerStyle::videoFit`
places the picture: `Contain` (fitted whole, letterboxed; the default),
`Cover` (filling the element, cropped) or `Pixels` (its own pixels at
`zoomPercent`, or those of a picture `zoomReferenceHeight` high, so a
proxy file zooms as the original would), inside `videoInset` from the
element's edges - a host that
shows the player in place of a frame surface of its own gives it the same
inset and fit, and the picture stays put. `showSafeArea` draws a dashed
title-safe guide over the picture, `safeAreaInset` (5 % by default) of its
width and height in from each edge, in `safeAreaColor`.

**No picture.** While there is none, the surface says why: "No video loaded",
"Buffering...", or that none will come - which decoder this computer lacks and
what usually adds it, or "This video cannot be played." with the system's
reason. When nothing plays, the bar is greyed and does nothing, as with no
clip. When only the sound cannot be decoded the picture plays and a line above
it says so, shown and hidden with the bar. `GetStageMessage()` returns what the
surface says, empty with a picture; a host needs no message of its own.

Where a package brings the decoder and UltraDrivers is there (beside the
program or on the PATH; Linux), an Install button stands under that reason, or
at the end of the line about the sound, and opens it. `OffersInstall()` says
whether it is shown. The clip has to be opened again after the installation.

**The clip's end.** The element's `onEnded` comes on the UI thread, from the
event loop, so it may load the next clip, change a label or destroy the
player. It is about the clip that is loaded: when another one was loaded, the
clip was closed or it was played again before the event loop came to it, it
does not come.

<!-- doc-check: std::vector<std::string> clips; size_t at = 0; -->
```cpp
auto screen = CreateVideoPlayer("screen", 10, 10, 640, 400);
screen->onEnded = [&, player = screen.get()]() {
    at = (at + 1) % clips.size();
    player->LoadFromFile(clips[at]);
    player->Play();
};
```

**Full screen.** With `VideoPlayerStyle::showFullScreenButton` the bar ends
in a full-screen button, and a double click on the picture does the same.
The player does not take the screen itself: it calls `onFullScreenRequested`,
and the host gives it the room - lays it over its window and makes that full
screen - and says so with `SetFullScreen`. From then on the button leads
back, and the player, given the focus, takes the keys: Escape and F11 ask to
leave, Space plays and pauses, Left and Right go 5 seconds back and on. The
callback comes from within the player's own event, so a host that moves the
player to another container does it once that is over:

```cpp
auto video = CreateVideoPlayer("video", 10, 10, 640, 400);
VideoPlayerStyle withButton = video->GetStyle();
withButton.showFullScreenButton = true;
video->SetStyle(withButton);
video->onFullScreenRequested = [video](bool on) {
    UltraCanvasApplicationBase::GetCurrent()->PostToUIThread([video, on]() {
        if (auto* window = video->GetWindow()) window->SetFullscreen(on);
        // ... and the player over everything else in it, or back in its place
        video->SetFullScreen(on);
        video->SetFocus(on);
    });
};
```

`UltraCanvasVideoRecorderElement` — live camera preview with a REC/stop button,
elapsed-time readout, blinking record indicator, and a camera picker popup.
`OpenCamera()`, `StartRecording()/StopRecording()`, `ShowSaveDialog()`.
Its callbacks (`onRecordStarted`, `onRecordStopped`, `onSaved`,
`onPermissionChanged`, `onError`, `onZoomChanged`) come on the UI thread, so
they may change a label or close a dialog; what the camera reports on a thread
of its own comes with the event loop's next turn, and an error of a camera
closed since does not come at all. The recorder's own callbacks, on
`UltraCanvasVideoRecorder`, come on whichever thread the camera reports on.

```cpp
auto player = CreateVideoPlayer("player", 10, 10, 640, 400);
player->LoadFromFile("clip.mp4");
player->Play();

auto rec = CreateVideoRecorder("rec", 10, 10, 640, 420);
rec->OpenCamera();
rec->ShowSaveDialog();   // pick a path, then records to it
```

As a viewfinder - a camera to look through, with nothing to record - the
recorder element fills its place and shows no bar: `previewFit` says how the
camera's picture sits in it (`ImageFitMode::Contain`, all of it, or `Cover`,
cut off at the sides), `cornerRadius` rounds it, and with the record button,
the elapsed time and the camera list off there is no control bar
(`HasControlBar()`). `GetRecorder()->GetPreviewFrame` still gives whole
frames. QRreader's camera page is this (`Apps/QRreader`).

```cpp
auto finder = CreateVideoRecorder("finder", 0, 0, 360, 480);
VideoRecorderStyle look = finder->GetStyle();
look.previewFit = ImageFitMode::Cover;
look.cornerRadius = 12.0f;
look.showRecordButton = look.showElapsedTime = look.showCameraSelect = false;
finder->SetStyle(look);
```

Two fingers moved apart on the preview zoom a camera that can, up to
`VideoRecorderStyle::pinchZoomLimit` (10.0; at 1.0 they do nothing), and
`onZoomChanged` says how far, for a control that shows the factor. Buttons for
the light and the zoom are the application's, on `GetRecorder()`:

```cpp
auto finder = CreateVideoRecorder("finder", 0, 0, 360, 480);
auto factor = CreateLabel("factor", 0, 490, 100, 24, "1.0");
finder->onZoomChanged = [label = factor.get()](double zoom) {
    label->SetText(UltraLocalisation::FormatNumber(zoom, 1));
};
```

`UltraCanvasVideoTile` (`UltraCanvasVideoTile.h`) — a picture fed frame by
frame from **any thread**: a call's video (UltraRTC, ChatCube), a self view,
frames a program decodes itself. `PushFrame` copies the pixels (RGBA or BGRA,
any stride) into a one-frame inbox; the newest frame wins, and one upload to
the UI thread is in flight at a time, so a fast producer never queues up
work. `ClearFrame` (any thread) goes back to the caption. On the UI thread:
`SetCaption` (shown without a frame - "Connecting…", "Camera off"),
`SetFit` (`VideoTileFit::Contain`, whole and letterboxed, or `Cover`,
filling and cropped), `SetMirrored` (a self view, from the next frame) and
`SetStyle` (`VideoTileStyle`: background, caption colour and size, corner
radius - it clips the picture too - and border). Without an application
loop the next `Render` picks the pending frame up.

```cpp
auto tile = std::make_shared<UltraCanvasVideoTile>("remote", 0, 0, 640, 360);
tile->SetFit(VideoTileFit::Cover);
tile->SetCaption("Connecting...");

// From a decoder or capture thread, for every picture:
std::vector<uint8_t> rgba(640 * 360 * 4, 128);
tile->PushFrame(rgba.data(), 640, 360);                     // RGBA, rows packed
tile->PushFrame(rgba.data(), 640, 360, 640 * 4, VideoTilePixelFormat::BGRA32);
```

### Devices — `UltraCanvasVideoDevices.h`

`ListCameras()`, `GetDefaultCamera()`, `GetCameraPermission()`,
`RequestCameraPermission()`, `GetBackendName()`, `IsAvailable()`.

`RequestCameraPermission` asks the person where the system does (Android, iOS,
macOS). Its answer comes on the UI thread and never before the call returns.
Once it was refused the system does not ask again: offer `OpenAppSettings()`
(`UltraCanvasUtils.h`), which opens the app's page in a phone's settings and
does nothing on a desktop.

```cpp
UltraCanvasVideoDevices::RequestCameraPermission([finder](bool granted) {
    if (granted) finder->OpenCamera();
    else OpenAppSettings();
});
```

## Following the theme

A player, a recorder and a tile are a dark stage with a translucent bar
whatever the window, so `VideoPlayerStyle::FromTheme`,
`VideoRecorderStyle::FromTheme` and `VideoTileStyle::FromTheme` take from
the framework theme (`UltraCanvasTheme.md`) only what reads on it: the
accent for the progress fill and the hovered icons, danger for the record
button, the caption at the caption size and a hairline where a tile draws
a border. The stage, the bar and the tile's caption ink are the element
roles `video-player.stage`, `video-player.control-bar`,
`video-recorder.stage`, `video-recorder.control-bar`, `video-tile.stage`
and `video-tile.caption` where a theme names them. Under the theme policy
a new element follows the theme by itself (`ApplyTheme`); a `SetStyle` by
hand stops that, `SetFollowTheme(true)` after it keeps both.

```cpp
auto player = std::make_shared<UltraCanvasVideoPlayerElement>("player", 0, 0, 640, 400);
VideoPlayerStyle cover = player->GetStyle();
cover.videoFit = VideoPlayerFit::Cover;
player->SetStyle(VideoPlayerStyle::FromTheme(UltraCanvasTheme::Current(), cover));
player->SetFollowTheme(true);
auto tile = std::make_shared<UltraCanvasVideoTile>("tile");
tile->SetStyle(VideoTileStyle::FromTheme());
```

## Adding a container or codec

The platform backend (GStreamer / Media Foundation / AVFoundation) is not the
only way a video source can be decoded. An application that brings its own
container registers it with `RegisterVideoCodecPlugin`
(`libspecific/Video/VideoCodecPlugin.h`), supplying a factory that returns an
`IVideoDecodeSession`:

```cpp
#include "../libspecific/Video/VideoCodecPlugin.h"

MediaCodecRegistration codec;
codec.extension   = "ivf";
codec.description = "Indexed Video Format";
codec.kind        = MediaCodecKind::Video;
RegisterVideoCodecPlugin(codec, [](const std::string& source,
                                   const VideoDecodeOptions& opts) {
    return MyApp::OpenIvf(source, opts);
});
```

`UltraCanvasVideoPlayer` then opens it, `CaptureVideoThumbnail` grabs a poster
frame from the same factory, and the media viewer, the Filer's categories, the
format inventory and the file dialogs all pick the format up. A registered codec
takes precedence over the platform backend for the sources it claims — the
backend never declines one, so a fallback ordering could not reach a plugin. See
[UltraCanvasMediaCodecRegistry.md](UltraCanvasMediaCodecRegistry.md).

## Build

```
cmake -DULTRACANVAS_ENABLE_VIDEO=ON ...
```

On Debian/Ubuntu, the GStreamer backend needs:

```
sudo apt install libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev \
                 gstreamer1.0-plugins-good gstreamer1.0-plugins-bad gstreamer1.0-libav
```

(`-plugins-bad`/`-libav` provide H.264/H.265 encode + MP4 mux for recording.)

The UltraCanvas package for Linux brings the plugins that play video, because the
installed ones fit only the GStreamer version they were built for: see
[GStreamer in the Linux packages](UltraCanvasAudio.md#gstreamer-in-the-linux-packages).

## Notes / follow-ups

- **Linux:** recording AAC audio uses `voaacenc`; swap to `avenc_aac`/`faac` if
  that element isn't present in the local GStreamer install. Hardware-accelerated
  decode happens transparently when GStreamer selects a VA-API / NVDEC / d3d11
  decoder.
- **Windows (Media Foundation):** the C++ backend links
  `mf mfplat mfreadwrite mfuuid ole32 shlwapi`. Recording aggregates the camera
  and microphone into one `IMFMediaSource` (`MFCreateAggregateSource`) so a
  single `IMFSourceReader` yields A/V samples on one synchronized timeline,
  which an `IMFSinkWriter` encodes to H.264 video + AAC audio in an MP4. Set
  `VideoCaptureConfig::captureAudio = false` for a video-only file.
- **macOS (AVFoundation):** the backend is Objective-C++ (`.mm`, built with
  `-fobjc-arc`) and links `AVFoundation CoreMedia CoreVideo Foundation`.
  `AVCaptureMovieFileOutput` records video **and** audio. Camera access requires
  an `NSCameraUsageDescription` (and `NSMicrophoneUsageDescription`) entry in the
  app's Info.plist; without it macOS terminates the app when it opens the
  device. A signed app (hardened runtime, which notarization requires) also
  needs the `com.apple.security.device.camera` (and
  `com.apple.security.device.audio-input`) entitlement, or the request is
  refused before the user is asked. For the apps in this repository
  `package-macos.sh` writes both from one line per app in `camera_usage` /
  `microphone_usage`.
- All three backends report frames as `VideoPixelFormat::BGRA32`, matching
  Cairo's `ARGB32` byte layout, so the UI uploads them without a swizzle.

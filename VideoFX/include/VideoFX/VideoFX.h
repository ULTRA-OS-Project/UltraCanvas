// VideoFX/include/VideoFX/VideoFX.h
// Public API of the VideoFX module - video probing, frame extraction, and a
// segment timeline that is trimmed, filtered, joined and encoded to a file.
// Version: 0.20.0 - VideoFXFrameRecorder::PushAudio: a recording with sound
// Version: 0.19.0 - VideoFX_Rewrap: a damaged file's readable packets copied into a new one, index afresh
// Version: 0.18.0 - VideoFX_SetTextRenderer / VideoFX_DrawTextOverlays: text overlays drawn by the host
// Version: 0.17.0 - VideoFXFrameRecorder: frames pushed one by one encoded to a file as they come
// Version: 0.16.0 - VideoFX_UseProxies scales a Blur's radius to the proxy as it does a Crop
// Version: 0.14.0 - VideoFX_GetFileFormats: what this build reads and writes;
//                  VideoFX_SetPictureReader: picture types the host application reads
// Version: 0.12.0
// Last Modified: 2026-12-04
// Author: UltraCanvas Framework
#pragma once

/**
 * @file VideoFX.h
 * @brief VideoFX - video editing and conversion engine (stage 1)
 *
 * Standalone module (no UltraCanvas UI dependency). FFmpeg does the decoding,
 * filtering and encoding, entirely behind this API: no FFmpeg type or header
 * reaches a caller.
 *
 * @code
 * #include <VideoFX/VideoFX.h>
 * using namespace VideoFX;
 *
 * VideoFXMediaInfo info;
 * if (VideoFX_Probe("holiday.mp4", info) != VideoFXResult::Ok) {
 *     std::cerr << VideoFX_GetLastError() << "\n";
 * }
 *
 * // Seconds 10..25, warmer, faded in and out, as a 720p MP4
 * VideoFXSegment clip = VideoFXSegment::FromFile("holiday.mp4", 10.0, 25.0);
 * clip.effects = { VideoFXEffect::Temperature(0.3), VideoFXEffect::FadeIn(1.0),
 *                  VideoFXEffect::FadeOut(1.0) };
 * VideoFX_Export({ clip }, "cut.mp4", VideoFXExportSettings::WebMP4(720),
 *                [](double f) { std::cout << int(f * 100) << "%\r"; return true; });
 * @endcode
 *
 * All calls are blocking and thread-safe for independent jobs; run them on a
 * worker thread, or use VideoFXExportJob, which does that for you.
 */

#include "VideoFXTypes.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace VideoFX {

// ============================================================================
// MODULE
// ============================================================================

// VideoFX's own version, as set by project() in VideoFX/CMakeLists.txt
std::string VideoFX_GetVersion();

// The engine behind it, e.g. "FFmpeg 6.1.1 (libavformat 60.16.100)";
// "unavailable" when the module was built without it.
std::string VideoFX_GetBackendVersion();

// true when the module was built with its backend (otherwise every operation
// returns VideoFXResult::NotAvailable)
bool VideoFX_IsAvailable();

// Reason for the last failure on the calling thread ("" after a success)
std::string VideoFX_GetLastError();

// Readable name of a result code ("Ok", "Encoder not available", ...)
const char* VideoFX_ResultToString(VideoFXResult result);

// Whether this build can encode the codec (e.g. H.265 needs libx265) - with
// an acceleration, whether an encoder of that kind works on this machine
// (Hardware: any hardware encoder, not the software fallback)
bool VideoFX_IsVideoEncoderAvailable(VideoFXVideoCodec codec,
                                     VideoFXAcceleration acceleration = VideoFXAcceleration::Auto);

// Every encoder this build has for a codec (Auto = for every codec),
// software and hardware, each tried once on this machine: what a settings
// dialog offers. The first call takes a moment (each hardware encoder
// encodes a frame); the answers are kept.
std::vector<VideoFXEncoderInfo> VideoFX_ListVideoEncoders(VideoFXVideoCodec codec = VideoFXVideoCodec::Auto);

// The encoder an export with this codec and acceleration would use, e.g.
// "h264_nvenc"; "" when there is none
std::string VideoFX_ChooseVideoEncoder(VideoFXVideoCodec codec, VideoFXAcceleration acceleration);

// "NVENC", "Quick Sync", ... - for a settings dialog
const char* VideoFX_AccelerationName(VideoFXAcceleration acceleration);

bool VideoFX_IsAudioEncoderAvailable(VideoFXAudioCodec codec);

// The files this build reads and writes, asked of the FFmpeg it is linked
// against: the video and sound containers (an import reads them, an export
// writes those whose muxer and usual encoder are here) and the still
// pictures its decoders open. An application's file dialogs - through its
// framework's format registry - offer these, never a list of their own.
// Empty when the module was built without its backend.
std::vector<VideoFXFileFormat> VideoFX_GetFileFormats();

// The host application's reader for picture types (VideoFXPictureReader).
// VideoFX_Probe, VideoFX_ExtractFrame and VideoFX_ExtractThumbnails read
// files of those types through it instead of FFmpeg, and so does
// everything built on them: image segments, picture overlays, slideshows.
// VideoFX_GetFileFormats then reports them read. A reader with no extensions
// takes the reader away.
void VideoFX_SetPictureReader(VideoFXPictureReader reader);

// Whether text overlays can be drawn (FFmpeg built with libfreetype)
bool VideoFX_IsTextOverlayAvailable();

// The font of text overlays that set no fontPath. Unless set, VideoFX takes
// the framework's bundled Ubuntu font from next to the application
// (share/media/fonts, Resources/media/fonts - where UltraCanvas apps ship
// media/), then a system sans font, then fontconfig's "Sans". An export whose
// text has no usable font fails up front with NotAvailable.
// Returns false (and changes nothing) when the file does not exist;
// "" returns to the automatic choice.
bool VideoFX_SetDefaultFontPath(const std::string& path);

// The font file that will be used; "" = none found (fontconfig, if any)
std::string VideoFX_GetDefaultFontPath();

// A text renderer draws a text overlay the host's way: given the overlay and
// the height of the frame it is drawn for, it fills `picture` (RGBA,
// straight alpha) with the text as it lies over the frame - its shadow and
// band too - and returns true; false leaves the overlay to the backend's
// text filter. It is asked for every text overlay and draws those it wants
// (UltraCanvas's draws the ones that name a fontFamily - see
// VideoFXOverlay); what it draws is laid over the frame as a picture, placed
// and timed as the text overlay was, sized as a share of the frame's height.
// It runs on the thread that calls VideoFXExportJob::Start, VideoFX_Export,
// VideoFX_RenderProject or VideoFXPreview::Open - the export's own thread
// never calls it - so a renderer on a UI toolkit works from the UI thread.
using VideoFXTextRenderer = std::function<bool(const VideoFXOverlay& overlay, int frameHeight, VideoFXFrame& picture)>;

// Installs a text renderer (an empty one takes it away). Call it once, at
// the start, before anything renders.
void VideoFX_SetTextRenderer(VideoFXTextRenderer renderer);
bool VideoFX_HasTextRenderer();

// The text overlays the renderer draws, turned into picture overlays for a
// frame `frameHeight` pixels high; the others are left as they are. The
// calls above do it themselves; a host does it to see what they will render.
void VideoFX_DrawTextOverlays(std::vector<VideoFXSegment>& segments, int frameHeight);

// Backend diagnostics to stderr: false (default) = errors only
void VideoFX_SetVerboseLogging(bool verbose);

// ============================================================================
// INSPECTION
// ============================================================================

// Container, duration and every stream of a media file
VideoFXResult VideoFX_Probe(const std::string& path, VideoFXMediaInfo& info);

// The frame shown at `seconds`, as RGBA, rotated as the file says it should be
// displayed. maxWidth / maxHeight (0 = no limit) scale it down keeping the
// aspect ratio.
VideoFXResult VideoFX_ExtractFrame(const std::string& path, double seconds, VideoFXFrame& frame,
                                   int maxWidth = 0, int maxHeight = 0);

// `count` frames evenly spaced over the duration (a filmstrip / scrub bar)
VideoFXResult VideoFX_ExtractThumbnails(const std::string& path, int count,
                                        std::vector<VideoFXFrame>& frames,
                                        int maxWidth = 160, int maxHeight = 90);

// Write a frame as PNG or JPEG, chosen by the extension (.png / .jpg / .jpeg)
VideoFXResult VideoFX_SaveFrameImage(const VideoFXFrame& frame, const std::string& path);

// The loudness envelope of a file's sound - a song, or a video's soundtrack -
// mixed to mono and cut into `blocksPerSecond` blocks a second (1..1000),
// each with its lowest and highest sample and its RMS: what a timeline or a
// player draws as the waveform. Seconds `start`..`end` of the file (`end` 0 =
// to the end). 50 blocks a second draws a clip at any zoom a timeline shows;
// a whole three-minute song is then some 100 KB. The file is read from its
// start, so a range saves memory, not time. NoMediaStreams for a file
// without sound.
VideoFXResult VideoFX_ExtractWaveform(const std::string& path, VideoFXWaveform& waveform,
                                      double blocksPerSecond = 50.0,
                                      double start = 0.0, double end = 0.0);

// ============================================================================
// EDITING AND EXPORT
// ============================================================================

// The general call: play `segments` one after another, each with its own trim,
// speed and effects, and encode the result to `outputPath`.
VideoFXResult VideoFX_Export(const std::vector<VideoFXSegment>& segments,
                             const std::string& outputPath,
                             const VideoFXExportSettings& settings = {},
                             const VideoFXProgressCallback& progress = {});

// Re-encode a whole file with other settings (format, size, codec, quality)
VideoFXResult VideoFX_Transcode(const std::string& inputPath, const std::string& outputPath,
                                const VideoFXExportSettings& settings = {},
                                const VideoFXProgressCallback& progress = {});

// Keep seconds start..end (end 0 = to the end), re-encoded frame-accurately
VideoFXResult VideoFX_Trim(const std::string& inputPath, const std::string& outputPath,
                           double start, double end,
                           const VideoFXExportSettings& settings = {},
                           const VideoFXProgressCallback& progress = {});

// Apply effects to a whole file
VideoFXResult VideoFX_ApplyEffects(const std::string& inputPath, const std::string& outputPath,
                                   const std::vector<VideoFXEffect>& effects,
                                   const VideoFXExportSettings& settings = {},
                                   const VideoFXProgressCallback& progress = {});

// Join files end to end; they may differ in size, rate and codec
VideoFXResult VideoFX_Concatenate(const std::vector<std::string>& inputPaths,
                                  const std::string& outputPath,
                                  const VideoFXExportSettings& settings = {},
                                  const VideoFXProgressCallback& progress = {});

// Audio track only (container / codec from the output extension or settings)
VideoFXResult VideoFX_ExtractAudio(const std::string& inputPath, const std::string& outputPath,
                                   const VideoFXExportSettings& settings = {},
                                   const VideoFXProgressCallback& progress = {});

// Cut without re-encoding: fast and lossless, but the cut starts at the
// keyframe at or before `start`. Streams are copied into the output container.
VideoFXResult VideoFX_TrimLossless(const std::string& inputPath, const std::string& outputPath,
                                   double start, double end,
                                   const VideoFXProgressCallback& progress = {});

// Repair by copying: every packet of `inputPath` that can still be read
// copied into `outputPath` (the container its extension names) - nothing
// decoded, nothing encoded - and the index written afresh, at the front of an
// MP4 / MOV. Read tolerantly: a corrupt packet is dropped, a missing
// timestamp generated, one that would run backwards skipped, and a file that
// ends early ends the copy there. What rescues a file whose container is
// damaged but whose packets are readable (one cut short after its movie
// header, a broken sample table); a file FFmpeg cannot open at all - an MP4
// with no moov - gives OpenFailed. `droppedPackets` (may be null) is how
// many were left out.
VideoFXResult VideoFX_Rewrap(const std::string& inputPath, const std::string& outputPath,
                             const VideoFXProgressCallback& progress = {},
                             int* droppedPackets = nullptr);

// A video of still images, each moving slowly ("Ken Burns"), joined by
// transitions, with optional captions. Without a size in `settings` the
// output is 1920x1080 at 30 fps.
VideoFXResult VideoFX_CreateSlideshow(const std::vector<std::string>& imagePaths,
                                      const std::string& outputPath,
                                      const VideoFXSlideshowOptions& options = {},
                                      const VideoFXExportSettings& settings = {},
                                      const VideoFXProgressCallback& progress = {});

// The tempo and beat times of a file's sound (music, or a video's
// soundtrack). Finds no beat (bpm 0, Ok) in speech, noise or silence.
VideoFXResult VideoFX_DetectBeats(const std::string& path, VideoFXBeatInfo& info);

// Frontal faces in an image, as fractions of it, largest first - VideoFX's
// built-in detector (OpenCV's trained frontal-face cascade, evaluated by
// VideoFX's own code; no OpenCV is linked). Works without FFmpeg too.
// Finds faces looking roughly at the camera and at least about 1/40 of the
// image's longer side; profiles and heavily tilted heads are missed.
VideoFXResult VideoFX_DetectFaces(const VideoFXFrame& image, std::vector<VideoFXRect>& faces);

// ============================================================================
// PROJECT FILES
// ============================================================================
// Format version this build writes, and the newest it reads
constexpr int kVideoFXProjectFormatVersion = 1;

// Write `project` to `path` (a .vfxproj, UTF-8 JSON). The file is written
// beside the old one and moved over it only when complete, so a crash or a
// full disk never leaves half a project behind. Refused (InvalidArgument):
// media given only as pixels in memory, which a file cannot point to.
VideoFXResult VideoFX_SaveProject(const VideoFXProject& project, const std::string& path);

// Read a project. Paths come back absolute. `missingMedia`, when given, lists
// the media files that no longer exist - the project still loads, so an app
// can offer to find them. A project from a newer VideoFX is refused
// (InvalidArgument) rather than half-read; fields it does not know are ignored.
VideoFXResult VideoFX_LoadProject(const std::string& path, VideoFXProject& project,
                                  std::vector<std::string>* missingMedia = nullptr);

// The same as text, for an app keeping projects elsewhere (a database, an
// undo history). Relative paths are taken against / written relative to
// `baseDirectory` ("" = keep them as they are).
VideoFXResult VideoFX_ProjectToJson(const VideoFXProject& project, std::string& json,
                                    const std::string& baseDirectory = "");
VideoFXResult VideoFX_ProjectFromJson(const std::string& json, VideoFXProject& project,
                                      const std::string& baseDirectory = "");

// Render a project: to `outputPath`, or to its own outputPath when "" is given
VideoFXResult VideoFX_RenderProject(const VideoFXProject& project, const std::string& outputPath = "",
                                    const VideoFXProgressCallback& progress = {});

// ============================================================================
// PROXY MEDIA - small stand-ins for large clips while editing
// ============================================================================
// 4K phone clips are slow to scrub. A proxy is the same clip at 540 lines
// with a keyframe every half second: make proxies once (in the background,
// VideoFX_CreateProxies), preview and play the timeline that
// VideoFX_UseProxies returns, and export the original timeline.
//
//     VideoFX_CreateProxies(timeline);                  // once; skips what exists
//     preview.Open(VideoFX_UseProxies(timeline), settings);
//     ...
//     VideoFX_Export(timeline, "final.mp4", settings);  // the originals
//
// Give the export size in `settings` when previewing over proxies: with
// width and height 0 the size is taken from the first segment, which is
// then the proxy.

// <user cache folder>/VideoFX/Proxies: ~/.cache (XDG_CACHE_HOME) on Linux,
// ~/Library/Caches on macOS, %LOCALAPPDATA% on Windows
std::string VideoFX_GetDefaultProxyDirectory();

// Where the proxy of `clip` is (or would be) kept; "" when the clip does not
// exist. Depends on the clip's path, size and modification time and on the
// proxy settings, so it changes when any of them does.
std::string VideoFX_ProxyPath(const std::string& clip, const VideoFXProxySettings& settings = {});

// Whether that proxy has been made
bool VideoFX_HasProxy(const std::string& clip, const VideoFXProxySettings& settings = {});

// Make the proxy of `clip`, unless it exists. `editPath`, when given, gets
// the file to edit with: the proxy - or the clip itself when it has no
// picture or is no taller than a proxy, which then is not made. The proxy is
// written under a temporary name and renamed when complete, so a crash or a
// cancel never leaves a half proxy that would be taken for a whole one.
VideoFXResult VideoFX_CreateProxy(const std::string& clip, const VideoFXProxySettings& settings = {},
                                  const VideoFXProgressCallback& progress = {}, std::string* editPath = nullptr);

// Proxies for every clip a timeline plays - its file segments and its
// picture-in-picture videos - each once, the progress weighted by length.
// Stops at the first failure.
VideoFXResult VideoFX_CreateProxies(const std::vector<VideoFXSegment>& segments,
                                    const VideoFXProxySettings& settings = {},
                                    const VideoFXProgressCallback& progress = {});

// The timeline with every clip that has a proxy replaced by it; the rest as
// they are. The effects in the clip's pixels - a Crop's rectangle, a Blur's
// radius, on the segment or on a picture-in-picture video - are scaled to
// the proxy's, so the preview looks as the export will.
// A picture-in-picture video at its own pixel size (imageHeight 0) keeps its
// original, which a proxy would shrink. `replaced`, when given, counts the
// segments and overlays switched.
std::vector<VideoFXSegment> VideoFX_UseProxies(const std::vector<VideoFXSegment>& segments,
                                               const VideoFXProxySettings& settings = {},
                                               int* replaced = nullptr);

// Delete every proxy in the cache folder (and any left half-made); nothing
// else there is touched. `filesRemoved` / `bytesFreed`, when given, say how
// much went.
VideoFXResult VideoFX_ClearProxies(const VideoFXProxySettings& settings = {}, int* filesRemoved = nullptr,
                                   uint64_t* bytesFreed = nullptr);

// ============================================================================
// PREVIEW - frames of a timeline, for an editor's viewer
// ============================================================================
// The output frame at a time of a timeline, as an export would make it: the
// segment playing then, trimmed, sped, filtered and fitted to the output
// size the settings decide, its overlays drawn, and inside a transition's
// overlap the two segments blended by that transition. Music is ignored.
// Open plans the timeline once (every file probed, as an export does), and
// RenderFrame then costs one frame: a seek and a decode of the one source
// playing, and the segment's filter chain over that single frame. A viewer
// scrubbing keeps one of these open; VideoFX_RenderFrame below does the
// three steps in one call for a single picture.
class VideoFXPreview {
public:
    VideoFXPreview();
    ~VideoFXPreview();
    VideoFXPreview(const VideoFXPreview&) = delete;
    VideoFXPreview& operator=(const VideoFXPreview&) = delete;

    VideoFXResult Open(const std::vector<VideoFXSegment>& segments, const VideoFXExportSettings& settings = {});
    void Close();
    bool IsOpen() const;
    double GetDuration() const;      // seconds, the transitions' overlaps subtracted; 0 when the last segment is open-ended
    int GetWidth() const;            // the output frame size the settings decide
    int GetHeight() const;
    double GetFrameRate() const;
    // The segment playing at `seconds` - an index into the segments given to
    // Open - and, when asked, how far into it; -1 before the start or past
    // the end. Inside a transition's overlap it is the segment being entered.
    int SegmentAt(double seconds, double* segmentSeconds = nullptr) const;
    // The frame at `seconds`, RGBA, no larger than maxWidth x maxHeight (0 =
    // the output size). InvalidArgument past the end.
    VideoFXResult RenderFrame(double seconds, VideoFXFrame& frame, int maxWidth = 0, int maxHeight = 0);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// One frame of a timeline in one call: Open, RenderFrame, Close
VideoFXResult VideoFX_RenderFrame(const std::vector<VideoFXSegment>& segments, double seconds, VideoFXFrame& frame,
                                  const VideoFXExportSettings& settings = {}, int maxWidth = 0, int maxHeight = 0);

// The segments and settings a slideshow is exported from - what
// VideoFX_CreateSlideshow builds before it exports: one image segment per
// photo with its seconds (all alike, fitted to the music, or on the beat),
// its motion, framing, regions kept in view, transition and caption, the
// fades at the ends, and in `settingsOut` the size, rate and music. For
// previewing a slideshow, or opening one on a timeline to change it.
VideoFXResult VideoFX_PlanSlideshow(const std::vector<std::string>& imagePaths, const VideoFXSlideshowOptions& options,
                                    const VideoFXExportSettings& settings, std::vector<VideoFXSegment>& segments,
                                    VideoFXExportSettings& settingsOut);

// A generated test clip (moving pattern + tone) - for tests and demos
VideoFXResult VideoFX_GenerateTestClip(const std::string& outputPath, double seconds,
                                       int width = 640, int height = 360,
                                       double frameRate = 25.0, bool withAudio = true);

// ============================================================================
// FRAME RECORDER - a live source encoded as its frames arrive
// ============================================================================
// A screen or window recording, a camera: the program captures a frame, says
// when it was taken, and the recorder encodes it into the file at once. The
// file grows as the recording runs and is complete after Close(); nothing is
// held back but the encoder's own look-ahead. The frame's time places it:
// frames are written at the settings' rate, a frame landing on a tick already
// written is dropped, and a gap (a slow capture) simply shows the last frame
// longer, so the recording keeps real time however many frames were caught.
//
//     VideoFXFrameRecorder recorder;
//     VideoFXRecorderSettings settings;
//     settings.frameRate = 20.0;
//     if (recorder.Open("recording.mp4", settings) != VideoFXResult::Ok) ...
//     while (recording) {
//         capture(pixels, width, height, stride);             // BGRA, as the screen gives it
//         recorder.PushFrame(pixels, width, height, stride, SecondsSinceStart(), VideoFXPixelLayout::BGRA);
//     }
//     recorder.Close();
//
// One recorder is used from one thread at a time (the capture thread); the
// calls block for as long as the encoder takes, a few milliseconds a frame
// with the default preset. With settings.audioSampleRate set the file has a
// sound track too: the capture of the microphone or the loudspeaker is the
// application's, which hands the samples to PushAudio on that same thread.
class VideoFXFrameRecorder {
public:
    VideoFXFrameRecorder();
    ~VideoFXFrameRecorder();                 // closes an open recording (its result is lost)
    VideoFXFrameRecorder(const VideoFXFrameRecorder&) = delete;
    VideoFXFrameRecorder& operator=(const VideoFXFrameRecorder&) = delete;

    // Creates `outputPath` (UTF-8) and opens the encoder - at once with a
    // size in the settings, else with the first frame. InvalidArgument for
    // a rate of 0, EncoderNotAvailable / UnsupportedFormat / WriteError as
    // for an export; a recorder already open is closed first.
    VideoFXResult Open(const std::string& outputPath, const VideoFXRecorderSettings& settings = {});
    // One frame: `pixels` holds `height` rows of `width` 32-bit pixels,
    // `stride` bytes apart, in `layout`; `seconds` is its time since the
    // recording began (the first frame's time is the file's zero). Ok for a
    // frame that was dropped as a duplicate of a tick already written.
    VideoFXResult PushFrame(const uint8_t* pixels, int width, int height, int stride, double seconds,
                            VideoFXPixelLayout layout = VideoFXPixelLayout::RGBA);
    // The same for an RGBA VideoFXFrame, at its `timestamp`.
    VideoFXResult PushFrame(const VideoFXFrame& frame);
    // Sound: `frames` samples a channel, interleaved float in [-1, 1], at the
    // settings' audioSampleRate and audioChannels; `seconds` is the first
    // one's time on the clock PushFrame uses. Blocks that follow each other
    // are joined without a seam; a gap of more than a fiftieth of a second
    // is filled with silence, and samples for a time already written are
    // left out, so sound and picture stay together. InvalidArgument when
    // the recording was opened without sound.
    VideoFXResult PushAudio(const float* interleaved, size_t frames, double seconds);
    // Flushes the encoder and finishes the file; the recorder can be opened
    // again. Ok when nothing was open. A recording with no frame at all is
    // closed as an empty file - the application deletes what it does not want.
    // A sound track that ends before the picture is filled up with silence.
    VideoFXResult Close();

    bool IsOpen() const;
    int64_t GetFrameCount() const;           // frames written (duplicates not counted)
    double GetDuration() const;              // seconds of video written so far
    bool HasAudio() const;                   // open, with a sound track
    double GetAudioDuration() const;         // seconds of sound taken so far
    int GetWidth() const;                    // the file's size; 0 until known
    int GetHeight() const;
    std::string GetEncoderName() const;      // "libx264", "h264_vaapi", ...; "" until open

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

// ============================================================================
// BACKGROUND EXPORT
// ============================================================================
// Runs VideoFX_Export on its own thread; poll it from a UI timer.
//
//     auto job = std::make_shared<VideoFXExportJob>();
//     job->Start(segments, "out.mp4", settings);
//     ... progressGauge->SetValue(job->GetProgress()); ...
//     if (!job->IsRunning()) { auto r = job->GetResult(); }
class VideoFXExportJob {
public:
    VideoFXExportJob() = default;
    ~VideoFXExportJob();                 // cancels and joins a running export
    VideoFXExportJob(const VideoFXExportJob&) = delete;
    VideoFXExportJob& operator=(const VideoFXExportJob&) = delete;

    // false if a job is still running
    bool Start(std::vector<VideoFXSegment> segments, std::string outputPath,
               VideoFXExportSettings settings = {});
    void Cancel();                       // asynchronous; IsRunning() turns false soon after
    VideoFXResult Wait();                // blocks until finished

    bool IsRunning() const { return running.load(); }
    double GetProgress() const { return progress.load(); }   // 0..1
    VideoFXResult GetResult() const { return result.load(); }
    std::string GetError() const;

private:
    std::thread worker;
    std::atomic<bool> running{false};
    std::atomic<bool> cancelRequested{false};
    std::atomic<double> progress{0.0};
    std::atomic<VideoFXResult> result{VideoFXResult::Ok};
    mutable std::mutex errorMutex;
    std::string error;
};

} // namespace VideoFX

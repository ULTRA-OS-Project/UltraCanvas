// libspecific/Video/VideoBackendGStreamer.cpp
// GStreamer-backed video backend. On Linux this is the platform-native media
// framework (GStreamer dispatches to V4L2 for cameras and VA-API / hardware
// decoders under the hood). Compiled only when ULTRACANVAS_ENABLE_VIDEO is ON
// and gstreamer-1.0 (+ app, + video, + pbutils) dev packages are present;
// otherwise the null backend is used.
//
// Threading model: a private GLib main loop runs on a dedicated thread so
// GStreamer bus messages and appsink callbacks fire off the UI thread. Decoded
// frames are converted to packed BGRA and handed up via the session callbacks;
// the engine buffers the latest frame for the UI thread to upload to a pixmap.
//
// Author: UltraCanvas Framework

#include "IVideoBackend.h"
#include "GStreamerPackages.h"
#include "GStreamerStart.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <gst/gst.h>
#include <gst/app/gstappsink.h>
#include <gst/base/gstbasesink.h>   // gst_base_sink_set_qos_enabled
#include <gst/video/video.h>
#include <gst/pbutils/pbutils.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <future>
#include <mutex>
#include <thread>
#include <cstring>

namespace UltraCanvas {

namespace {

// ---- One-time GStreamer init + shared main loop thread -------------------

// We run a *private* GLib main context on our own thread. Crucially we do NOT
// use the GLib default context: on Linux that context is owned by GTK, whose
// native file dialogs pump it from the UI thread via gtk_dialog_run(). Two
// threads iterating the same GMainContext corrupts GObject refcount/disposal
// state (observed as a heap double-free inside gtk_dialog_run). By owning a
// dedicated context here — and attaching every bus watch to it explicitly (see
// gst_bus_create_watch + g_source_attach in the sessions) — GStreamer's GLib
// activity stays fully isolated from GTK. Bus callbacks fire on this thread.
struct GstRuntime {
    GMainContext* ctx = nullptr;   // private context, isolated from GTK's default
    GMainLoop* loop = nullptr;
    std::thread thread;
    std::atomic<bool> running{false};

    bool Start() {
        if (running.load()) return true;
        if (!StartGStreamer()) return false;
        ctx = g_main_context_new();
        loop = g_main_loop_new(ctx, FALSE);
        running.store(true);
        thread = std::thread([this]() {
            // Make our context the thread-default so any sources GStreamer
            // creates internally on this thread also land off the GTK default.
            g_main_context_push_thread_default(ctx);
            g_main_loop_run(loop);
            g_main_context_pop_thread_default(ctx);
        });
        return true;
    }

    void Stop() {
        if (!running.load()) return;
        running.store(false);
        // Quit from inside the loop, not from here. g_main_loop_quit before
        // the thread has reached g_main_loop_run is lost - run then starts
        // and never returns, and the join below waits for ever (seen when a
        // process stopped the backend right after starting it, under load,
        // typically at exit). A source queued on the loop's context runs
        // whenever the loop does, early or late, and quits it from there.
        if (loop && ctx) {
            GSource* quit = g_idle_source_new();
            g_source_set_priority(quit, G_PRIORITY_HIGH);
            g_source_set_callback(quit, [](gpointer l) -> gboolean {
                g_main_loop_quit(static_cast<GMainLoop*>(l));
                return G_SOURCE_REMOVE;
            }, loop, nullptr);
            g_source_attach(quit, ctx);
            g_source_unref(quit);
        }
        if (thread.joinable()) thread.join();
        if (loop) { g_main_loop_unref(loop); loop = nullptr; }
        if (ctx) { g_main_context_unref(ctx); ctx = nullptr; }
    }

    GMainContext* Context() { return ctx; }

    ~GstRuntime() { Stop(); }
};

GstRuntime& Runtime() {
    static GstRuntime rt;
    return rt;
}

// Detach + destroy a bus watch GSource safely. The source is attached to the
// runtime's private GMainContext, which is being iterated on the loop thread;
// mutating its source list from another (UI) thread races GLib and corrupts the
// list. So we marshal the destroy onto the loop thread and wait. If the loop has
// already stopped (backend shutdown) we're single-threaded and can destroy here.
void DestroyBusSource(GSource* src) {
    if (!src) return;
    if (Runtime().running.load()) {
        std::promise<void> done;
        auto fut = done.get_future();
        struct C { GSource* s; std::promise<void>* p; } c{ src, &done };
        g_main_context_invoke_full(
            Runtime().Context(), G_PRIORITY_DEFAULT,
            [](gpointer p) -> gboolean {
                auto* c = static_cast<C*>(p);
                g_source_destroy(c->s);
                g_source_unref(c->s);
                c->p->set_value();
                return G_SOURCE_REMOVE;
            },
            &c, nullptr);
        fut.wait();
    } else {
        g_source_destroy(src);
        g_source_unref(src);
    }
}

// Build a UCVideoFrame from a GstSample whose caps are video/x-raw,format=BGRA.
// BGRA byte order matches Cairo's CAIRO_FORMAT_ARGB32 memory layout on
// little-endian hosts, so the UI layer can memcpy frames straight into a pixmap.
UCVideoFramePtr SampleToFrame(GstSample* sample) {
    if (!sample) return nullptr;
    GstCaps* caps = gst_sample_get_caps(sample);
    GstBuffer* buf = gst_sample_get_buffer(sample);
    if (!caps || !buf) return nullptr;

    GstVideoInfo vinfo;
    if (!gst_video_info_from_caps(&vinfo, caps)) return nullptr;

    GstMapInfo map;
    if (!gst_buffer_map(buf, &map, GST_MAP_READ)) return nullptr;

    const int w = GST_VIDEO_INFO_WIDTH(&vinfo);
    const int h = GST_VIDEO_INFO_HEIGHT(&vinfo);
    const int srcStride = GST_VIDEO_INFO_PLANE_STRIDE(&vinfo, 0);

    auto frame = std::make_shared<UCVideoFrame>();
    VideoFrameInfo fi;
    fi.width = w;
    fi.height = h;
    fi.pixelFormat = VideoPixelFormat::BGRA32;
    fi.stride = w * 4;   // we repack tightly

    auto& out = frame->MutableData();
    out.resize(static_cast<size_t>(fi.stride) * h);
    for (int y = 0; y < h; ++y) {
        std::memcpy(out.data() + static_cast<size_t>(y) * fi.stride,
                    map.data + static_cast<size_t>(y) * srcStride,
                    static_cast<size_t>(w) * 4);
    }

    GstClockTime ts = GST_BUFFER_PTS(buf);
    if (GST_CLOCK_TIME_IS_VALID(ts)) fi.pts = static_cast<double>(ts) / GST_SECOND;

    frame->SetInfo(fi);
    gst_buffer_unmap(buf, &map);
    return frame;
}

// ---- Missing decoders ----------------------------------------------------

// The four letters a file gives for a format GStreamer has no name for, or
// empty: the AVI reader passes them as a number, the MP4 reader in the type.
std::string UnknownFormatCode(const std::string& type, const GstStructure* stream) {
    static const std::string kInType = "/x-gst-fourcc-";
    const size_t at = type.find(kInType);
    if (at != std::string::npos) return type.substr(at + kInType.size());
    gint number = 0;
    if (!gst_structure_get_int(stream, "fourcc", &number)) return {};
    std::string code;
    for (int i = 0; i < 4; ++i) {
        const char c = static_cast<char>((static_cast<guint>(number) >> (8 * i)) & 0xFF);
        if (c > ' ' && c < 127) code += c;
    }
    return code;
}

// "H.264", not "ITU H.264 (High Profile)": a decoder is for all of it.
std::string FormatName(const GstCaps* caps) {
    // Two it describes as something else: "MPEG-4 AAC", "APE tag".
    const std::string type = gst_structure_get_name(gst_caps_get_structure(caps, 0));
    if (type == "audio/x-m4a") return "MP4";
    if (type == "application/x-ape") return "Monkey's Audio";
    GstCaps* plain = gst_caps_copy(caps);
    gst_structure_remove_fields(gst_caps_get_structure(plain, 0), "profile", "level", "variant", nullptr);
    gchar* name = gst_pb_utils_get_codec_description(plain);
    std::string out = name ? name : type;
    g_free(name);
    gst_caps_unref(plain);
    return out;
}

// What GStreamer's "missing-plugin" message is about, when that is the decoder
// of a picture or a sound, or what takes the file itself apart - GStreamer calls
// both a decoder. Not of subtitles, which nothing here shows; some are
// "application/...", as some file types are, and only those are in the list of
// packages.
bool ReadMissingDecoder(GstMessage* msg, MissingVideoDecoder& out) {
    if (!gst_is_missing_plugin_message(msg)) return false;
    const GstStructure* said = gst_message_get_structure(msg);
    const gchar* kind = said ? gst_structure_get_string(said, "type") : nullptr;
    GstCaps* caps = nullptr;
    if (!kind || std::strcmp(kind, "decoder") != 0 ||
        !gst_structure_get(said, "detail", GST_TYPE_CAPS, &caps, nullptr) || !caps)
        return false;

    std::string type;
    if (gst_caps_get_size(caps) > 0) type = gst_structure_get_name(gst_caps_get_structure(caps, 0));
    out.sound = type.rfind("audio/", 0) == 0;
    const bool picture = type.rfind("video/", 0) == 0 || type.rfind("image/", 0) == 0 ||
                         (type.rfind("application/", 0) == 0 && GStreamerReads(caps));
    if (out.sound || picture) {
        out.format = UnknownFormatCode(type, gst_caps_get_structure(caps, 0));
        if (out.format.empty()) {
            out.broughtBy = GStreamerPackageFor(caps);
            out.format = FormatName(caps);
        }
    }
    gst_caps_unref(caps);
    return out.sound || picture;
}

// ---- What this computer plays ---------------------------------------------
// The kinds CheckFormats asks for: the file type first, then the usual picture
// and sound inside it.
struct Need {
    Need(const char* caps, const char* plugin = nullptr) : caps(caps), plugin(plugin) {}
    const char* caps;
    const char* plugin;     // the one that has to be there, whatever else says it reads this
};

struct MediaKind {
    bool sound;
    std::string name;
    std::string files;
    std::vector<Need> needs;
};

std::vector<MediaKind> MediaKinds() {
    return {
        { false, "MP4 (H.264)", ".mp4, .m4v, .mov",
          { "video/quicktime", "video/x-h264", "audio/mpeg, mpegversion=(int)4" } },
        { false, "H.265 (HEVC)", ".mp4, .mkv", { "video/quicktime", "video/x-h265" } },
        { false, "AV1", ".mp4, .mkv, .webm", { "video/quicktime", "video/x-av1" } },
        { false, "WebM", ".webm",
          { "video/webm", "video/x-vp8", "video/x-vp9", "audio/x-opus", "audio/x-vorbis" } },
        { false, "Matroska", ".mkv", { "video/x-matroska" } },
        { false, "AVI (DivX, Xvid)", ".avi",
          { "video/x-msvideo", "video/mpeg, mpegversion=(int)4, systemstream=(boolean)false",
            "audio/mpeg, mpegversion=(int)1, layer=(int)3" } },
        { false, "Windows Media", ".wmv, .asf",
          { "video/x-ms-asf", "video/x-wmv, wmvversion=(int)3, format=(string)WMV3",
            "video/x-wmv, wmvversion=(int)3, format=(string)WVC1", "audio/x-wma, wmaversion=(int)2" } },
        { false, Tr("MPEG and TV recordings"), ".mpg, .ts, .m2ts, .vob",
          { "video/mpegts, systemstream=(boolean)true", "video/mpeg, mpegversion=(int)2, systemstream=(boolean)true",
            "video/mpeg, mpegversion=(int)2, systemstream=(boolean)false" } },
        { false, "3GP", ".3gp, .3g2",
          { "application/x-3gp", "video/x-h263, variant=(string)itu", "audio/AMR" } },
        { false, "QuickTime (Sorenson, Cinepak)", ".mov",
          { "video/quicktime", "video/x-svq, svqversion=(int)3", "video/x-cinepak" } },
        { false, "AVI (Indeo, MS-MPEG4)", ".avi",
          { "video/x-msvideo", "video/x-indeo, indeoversion=(int)5", "video/x-msmpeg, msmpegversion=(int)43" } },
        { false, "Motion JPEG", ".avi, .mov", { "video/x-msvideo", "image/jpeg" } },
        { false, "DV", ".dv", { "video/x-dv, systemstream=(boolean)true", "video/x-dv, systemstream=(boolean)false" } },
        { false, "Apple ProRes", ".mov", { "video/quicktime", "video/x-prores" } },
        // libav says it reads MXF, and never comes to an end of it
        { false, "MXF (DNxHD)", ".mxf", { { "application/mxf", "mxf" }, "video/x-dnxhd" } },
        { false, "Flash Video", ".flv",
          { "video/x-flv", "video/x-flash-video, flvversion=(int)1", "video/x-vp6-flash" } },
        { false, "RealMedia", ".rm, .rmvb",
          { "application/vnd.rn-realmedia", "video/x-pn-realvideo, rmversion=(int)4" } },
        { false, "Ogg Theora", ".ogv", { "application/ogg", "video/x-theora" } },
        { false, Tr("Dolby Digital and DTS sound"), "", { "audio/x-ac3", "audio/x-eac3", "audio/x-true-hd", "audio/x-dts" } },

        // A file of bare MP3 or FLAC frames needs the plug-in that finds them
        { true, "MP3", ".mp3", { { "audio/mpeg, mpegversion=(int)1, layer=(int)3", "audioparsers" } } },
        { true, "AAC", ".m4a, .aac, .m4b", { "audio/x-m4a", "audio/mpeg, mpegversion=(int)4" } },
        { true, "WAV", ".wav", { "audio/x-wav" } },
        { true, "FLAC", ".flac", { { "audio/x-flac", "audioparsers" } } },
        { true, "Ogg Vorbis", ".ogg, .oga", { "application/ogg", "audio/x-vorbis" } },
        { true, "Opus", ".opus", { "application/ogg", "audio/x-opus" } },
        { true, "Windows Media Audio", ".wma",
          { "video/x-ms-asf", "audio/x-wma, wmaversion=(int)2", "audio/x-wma, wmaversion=(int)3",
            "audio/x-wma, wmaversion=(int)4" } },
        { true, "Apple Lossless (ALAC)", ".m4a", { "audio/x-m4a", "audio/x-alac" } },
        { true, "AIFF", ".aiff, .aif", { "audio/x-aiff" } },
        { true, "Matroska", ".mka", { "audio/x-matroska" } },
        { true, "Dolby Digital", ".ac3", { "audio/x-ac3" } },
        { true, "DTS", ".dts", { "audio/x-dts" } },
        { true, "AMR", ".amr", { { "audio/x-amr-nb-sh", "audioparsers" }, "audio/AMR" } },
        { true, "Speex", ".spx", { "application/ogg", "audio/x-speex" } },
        { true, "WavPack", ".wv", { "audio/x-wavpack" } },
        { true, "Monkey's Audio", ".ape", { "application/x-ape" } },
        { true, "Musepack", ".mpc", { "audio/x-musepack" } },
        { true, "True Audio", ".tta", { "audio/x-ttafile", "audio/x-tta" } },
        { true, "RealAudio", ".ra", { "application/x-pn-realaudio", "audio/x-pn-realaudio, raversion=(int)8" } },
        { true, "Sun Audio", ".au, .snd", { "audio/x-au", "audio/x-mulaw" } },
        { true, Tr("Tracker music"), ".mod, .xm, .s3m, .it", { "audio/x-mod" } },
    };
}

// ---- One-shot thumbnail grab ---------------------------------------------

// Decode a single frame at a chosen timestamp using a throwaway pipeline that
// only touches the video track. We preroll to PAUSED (cheap; no audio sink, no
// rendering), seek accurately to the target time, then pull the preroll sample.
// Fully synchronous and self-contained: no main-loop thread or bus watch needed
// because every step here blocks until GStreamer reports completion.
UCVideoFramePtr GstGrabThumbnail(const std::string& source, const VideoThumbnailRequest& req) {
    if (!StartGStreamer()) return nullptr;

    gchar* uri = gst_uri_is_valid(source.c_str())
                     ? g_strdup(source.c_str())
                     : gst_filename_to_uri(source.c_str(), nullptr);
    if (!uri) return nullptr;

    // uridecodebin auto-plugs a demuxer + (hardware) decoder and exposes a
    // video pad that parse-launch delay-links to videoconvert. Any audio pad is
    // simply left unlinked. videoscale is a no-op here (we scale in software
    // afterwards) but keeps the caps negotiable across odd pixel-aspect ratios.
    GError* err = nullptr;
    GstElement* pipeline = gst_parse_launch(
        "uridecodebin name=ucthumb-dec ! videoconvert ! videoscale ! "
        "video/x-raw,format=BGRA,pixel-aspect-ratio=1/1 ! "
        "appsink name=ucthumb-sink sync=false max-buffers=1 drop=false",
        &err);
    if (err) g_error_free(err);
    if (!pipeline) { g_free(uri); return nullptr; }

    GstElement* dec  = gst_bin_get_by_name(GST_BIN(pipeline), "ucthumb-dec");
    GstElement* sink = gst_bin_get_by_name(GST_BIN(pipeline), "ucthumb-sink");
    if (dec) { g_object_set(dec, "uri", uri, nullptr); }
    g_free(uri);

    UCVideoFramePtr result;
    auto cleanup = [&]() {
        if (pipeline) {
            gst_element_set_state(pipeline, GST_STATE_NULL);
            gst_object_unref(pipeline);
        }
        if (dec)  gst_object_unref(dec);
        if (sink) gst_object_unref(sink);
    };

    if (!dec || !sink) { cleanup(); return result; }

    // Preroll. Blocks until the first frame is decoded and held, or failure.
    // A damaged file is told from a slow one, and answered at once.
    if (StartReading(pipeline, dec, GST_STATE_PAUSED) == GST_STATE_CHANGE_FAILURE ||
        !WaitUntilStarted(pipeline, 8 * GST_SECOND)) {
        cleanup(); return result;
    }

    // Decide where to grab. Default to a short way in (skip black/title frames),
    // clamped inside the clip.
    double target = req.timeSeconds;
    if (target < 0.0) {
        gint64 dur = 0;
        if (gst_element_query_duration(pipeline, GST_FORMAT_TIME, &dur) && dur > 0) {
            double durSec = static_cast<double>(dur) / GST_SECOND;
            target = std::min(durSec * 0.1, durSec > 1.0 ? 1.0 : durSec * 0.5);
        } else {
            target = 0.0;
        }
    }

    if (target > 0.0) {
        gint64 pos = static_cast<gint64>(target * GST_SECOND);
        if (gst_element_seek_simple(
                pipeline, GST_FORMAT_TIME,
                static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
                pos)) {
            // Wait for the post-seek preroll to settle so pull_preroll returns
            // the frame at the requested position rather than the old one.
            gst_element_get_state(pipeline, nullptr, nullptr, 8 * GST_SECOND);
        }
    }

    GstSample* sample = gst_app_sink_pull_preroll(GST_APP_SINK(sink));
    if (sample) {
        result = SampleToFrame(sample);
        gst_sample_unref(sample);
    }

    cleanup();
    return result;
}

// ---- Decode session (playbin + BGRA appsink) -----------------------------

class GstDecodeSession : public IVideoDecodeSession {
public:
    explicit GstDecodeSession(const std::string& source,
                              const VideoDecodeOptions& options = {})
        : sourceUri(source), opts(options) {}

    ~GstDecodeSession() override { Teardown(); }

    bool Build() {
        pipeline = gst_element_factory_make("playbin", "ucvideo-playbin");
        if (!pipeline) return false;

        appsink = gst_element_factory_make("appsink", "ucvideo-sink");
        if (!appsink) { Teardown(); return false; }

        GstCaps* caps = gst_caps_new_simple("video/x-raw",
                                            "format", G_TYPE_STRING, "BGRA", nullptr);
        g_object_set(appsink, "caps", caps, "emit-signals", TRUE,
                     "sync", TRUE, "max-buffers", 2, "drop", TRUE, nullptr);
        // Disable QoS on the video sink. With QoS enabled, a sink that renders a
        // frame "late" posts a QoS event upstream; the decoder reacts by skipping
        // decode up to the next keyframe. For an expensive codec whose software
        // decode can't quite keep up in real time (e.g. HEVC/hvc1) every frame
        // reads as late, so the decoder skips everything between keyframes and the
        // surface only refreshes once per GOP — i.e. every few seconds. A codec
        // that decodes comfortably in real time (e.g. H.264) never triggers this,
        // which is why only the heavy clip stutters. With QoS off the decoder
        // emits every frame; sync=TRUE still paces them to the clock (a frame that
        // is genuinely late is simply shown late rather than dropped to a
        // keyframe), so smooth motion is preserved and A/V stays anchored by the
        // FLUSH|ACCURATE seeks.
        gst_base_sink_set_qos_enabled(GST_BASE_SINK(appsink), FALSE);
        gst_caps_unref(caps);
        g_signal_connect(appsink, "new-sample", G_CALLBACK(&GstDecodeSession::OnNewSample), this);
        // While PAUSED (e.g. a paused scrub) the appsink emits new-preroll, not
        // new-sample, so without this the shown frame wouldn't refresh on a
        // paused seek.
        g_signal_connect(appsink, "new-preroll", G_CALLBACK(&GstDecodeSession::OnNewPreroll), this);

        // Route playbin's video through our appsink; audio uses the auto sink.
        g_object_set(pipeline, "video-sink", appsink, nullptr);

        // Pin the pipeline to the monotonic system clock. pulsesink's provided
        // GstAudioClock can latch a constant (garbage) value after a flushing
        // seek on PulseAudio, killing the pipeline clock so every sync=TRUE sink
        // (our video appsink + pulsesink) freezes forever on gst_clock_id_wait().
        // With the system clock forced, pulsesink runs slaved (skew) and a
        // misbehaving PA clock can no longer stall rendering. Set before the
        // first state change so clock distribution uses it from the start.
        GstClock* sysClock = gst_system_clock_obtain();
        gst_pipeline_use_clock(GST_PIPELINE(pipeline), sysClock);
        gst_object_unref(sysClock);

        // Audio-less session (hover previews, ambient video): drop playbin's
        // audio branch entirely by clearing GST_PLAY_FLAG_AUDIO. No audio
        // decode runs and no audio device is opened, so preroll can't stall on
        // a missing/broken audio server and the device isn't held for a clip
        // that will never be heard.
        if (opts.disableAudio) {
            gint flags = 0;
            g_object_get(pipeline, "flags", &flags, nullptr);
            flags &= ~0x2;   // GST_PLAY_FLAG_AUDIO (gstplay-enum.h not installed)
            g_object_set(pipeline, "flags", flags, nullptr);
        }

        // Audio sink. With the pipeline pinned to the system clock, pulsesink
        // runs as a clock SLAVE. The audio path's fixed device latency
        // (~buffer-time) is a constant ~67ms offset the system clock can't model;
        // the default slave-method=skew re-"corrects" that fixed offset every
        // cycle (thousands of "correct clock skew" warnings) until audio dies.
        // slave-method=none renders at the device's natural rate and treats the
        // offset as a constant (sub-perceptual) lip-sync delta — FLUSH|ACCURATE
        // seeks re-anchor audio+video together so it never compounds.
        // provide-clock=false also makes pulsesink unselectable as the pipeline
        // clock, so the post-flush garbage-clock freeze can't recur.
        if (!opts.disableAudio) {
            if (GstElement* asink = gst_element_factory_make("pulsesink", "ucvideo-asink")) {
                g_object_set(asink,
                             "slave-method", 2,      // GST_AUDIO_BASE_SINK_SLAVE_NONE
                             "provide-clock", FALSE, nullptr);
                // Without a PulseAudio server (a bare X session, a container, a
                // desktop on ALSA or JACK alone) pulsesink cannot open its
                // device, and a playbin given it fails to activate its sinks:
                // nothing plays, with or without sound. Probe it to READY
                // (where it connects) first; when it cannot, leave playbin's
                // autoaudiosink to find a sink that works - a silent one at
                // worst, which still runs the clock so the picture plays at
                // pace and the position is reported.
                gst_object_ref_sink(asink);
                if (gst_element_set_state(asink, GST_STATE_READY) != GST_STATE_CHANGE_FAILURE) {
                    gst_element_set_state(asink, GST_STATE_NULL);
                    g_object_set(pipeline, "audio-sink", asink, nullptr);  // playbin takes a ref
                }
                gst_object_unref(asink);
            }
            // else: pulsesink unavailable (rare) → leave playbin's autoaudiosink default.
        }

        gchar* uri = MakeUri(sourceUri);
        g_object_set(pipeline, "uri", uri, nullptr);
        g_free(uri);

        bus = gst_element_get_bus(pipeline);
        // Attach the bus watch to our private context (NOT the default one GTK
        // owns). gst_bus_add_watch() only ever targets the default context, so
        // we build the GSource ourselves and attach it explicitly.
        busSource = gst_bus_create_watch(bus);
        g_source_set_callback(busSource, (GSourceFunc)&GstDecodeSession::OnBus, this, nullptr);
        g_source_attach(busSource, Runtime().Context());

        // Preroll to PAUSED so duration/caps become queryable.
        StartReading(pipeline, pipeline, GST_STATE_PAUSED);

        // Only now: before this no thread reads yet, which is what OnOpening
        // takes for the end.
        openingSource = g_timeout_source_new(kOpeningStepMs);
        g_source_set_callback(openingSource, &GstDecodeSession::OnOpening, this, nullptr);
        g_source_attach(openingSource, Runtime().Context());
        return true;
    }

    bool Play() override  { return RequestState(GST_STATE_PLAYING); }
    bool Pause() override { return RequestState(GST_STATE_PAUSED); }
    bool Stop() override {
        bool ok = RequestState(GST_STATE_PAUSED);
        Seek(0.0);
        return ok;
    }

    bool Seek(double seconds) override {
        if (!pipeline) return false;
        {
            std::lock_guard<std::mutex> lk(seekMutex);
            ReleaseStaleSeekLocked();           // don't stay wedged on a lost ASYNC_DONE
            if (seekInFlight) {                 // coalesce to newest target
                pendingSeekSeconds = seconds;
                seekPending = true;
                return true;
            }
            seekInFlight = true;
            seekIssuedUs = g_get_monotonic_time();
        }
        return DoSeek(seconds);                 // issue outside the lock
    }

    double GetPosition() const override {
        if (!pipeline) return 0.0;
        gint64 pos = 0;
        if (gst_element_query_position(pipeline, GST_FORMAT_TIME, &pos))
            return static_cast<double>(pos) / GST_SECOND;
        return 0.0;
    }
    double GetDuration() const override {
        if (!pipeline) return 0.0;
        gint64 dur = 0;
        if (gst_element_query_duration(pipeline, GST_FORMAT_TIME, &dur) && dur > 0)
            return static_cast<double>(dur) / GST_SECOND;
        return 0.0;
    }
    const VideoStreamInfo& GetStreamInfo() const override { return streamInfo; }
    std::vector<MissingVideoDecoder> GetMissingDecoders() const override {
        std::lock_guard<std::mutex> lk(missingMutex);
        return missing;
    }

    void SetVolume(float v) override {
        listening = true;
        if (pipeline) g_object_set(pipeline, "volume", static_cast<double>(v), nullptr);
    }
    void SetMute(bool mute) override {
        listening = true;
        if (pipeline) g_object_set(pipeline, "mute", mute ? TRUE : FALSE, nullptr);
    }
    void SetLoop(bool loop) override { looping = loop; }
    void SetPlaybackRate(float r) override {
        const gdouble newRate = (r > 0.01f) ? r : 1.0;
        // A rate is applied through a flushing seek, so a "change" to the value
        // already in effect must be a no-op: the engine pushes its configured
        // (default 1.0) rate on every load, and a flushing seek at that moment
        // — while the initial preroll is still settling — discards the
        // prerolled first frame a paused still preview relies on.
        if (std::abs(newRate - rate) < 0.001) return;
        rate = newRate;
        Seek(GetPosition());
    }

private:
    static gchar* MakeUri(const std::string& src) {
        if (gst_uri_is_valid(src.c_str())) return g_strdup(src.c_str());
        return gst_filename_to_uri(src.c_str(), nullptr);
    }

    bool SetState(GstState s) {
        if (!pipeline) return false;
        return gst_element_set_state(pipeline, s) != GST_STATE_CHANGE_FAILURE;
    }

    // Apply a play/pause state, but defer it if a flushing seek is still in
    // flight: changing state mid-seek makes the pipeline compute base-time
    // against a stale running-time (→ fast catch-up playback) and can drop the
    // request. The deferred state is applied from the ASYNC_DONE handler once
    // the in-flight (and any coalesced) seek has fully settled.
    bool RequestState(GstState s) {
        listening = true;
        if (!pipeline) return false;
        {
            std::lock_guard<std::mutex> lk(seekMutex);
            targetState = s;
            ReleaseStaleSeekLocked();           // let play/pause through to recover a wedged pipeline
            if (seekInFlight) { statePending = true; return true; }
        }
        return SetState(s);
    }

    // Caller must hold seekMutex. If a flushing seek has been "in flight" far
    // longer than any real seek takes, its ASYNC_DONE was lost (e.g. the clock
    // stalled mid-seek). Free the slot so subsequent seeks / play-pause aren't
    // deferred forever — a Play/Pause that gets through re-bases the clock and
    // recovers the pipeline. The window is generous so it never preempts a seek
    // that is merely still settling (which would re-introduce overlap wedges).
    void ReleaseStaleSeekLocked() {
        if (seekInFlight && (g_get_monotonic_time() - seekIssuedUs) > kSeekStallUs) {
            seekInFlight = false;
            seekPending  = false;
        }
    }

    // Issues the actual flushing seek. The caller must have already claimed the
    // in-flight slot (seekInFlight == true). On success the slot is released
    // when the pipeline posts ASYNC_DONE (see OnBus); on outright refusal it is
    // released here so we don't wait for an ASYNC_DONE that will never come.
    // Never call this while holding seekMutex — gst_element_seek may block.
    bool DoSeek(double seconds) {
        gint64 pos = static_cast<gint64>(seconds * GST_SECOND);
        // ACCURATE (not KEY_UNIT): land the video pad on the exact requested
        // time so it matches where the audio pad — which owns the pipeline clock
        // — lands. KEY_UNIT snaps video to the preceding keyframe, leaving it
        // behind the audio clock so it races to catch up (fast playback) or
        // stalls against a clock it can't reach (frozen frame, audio plays on).
        gboolean ok = gst_element_seek(
            pipeline, rate, GST_FORMAT_TIME,
            static_cast<GstSeekFlags>(GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE),
            GST_SEEK_TYPE_SET, pos, GST_SEEK_TYPE_NONE, GST_CLOCK_TIME_NONE);
        if (!ok) {
            std::lock_guard<std::mutex> lk(seekMutex);
            seekInFlight = false;
            seekPending  = false;
        }
        return ok == TRUE;
    }

    static GstFlowReturn OnNewSample(GstAppSink* sink, gpointer user) {
        auto* self = static_cast<GstDecodeSession*>(user);
        GstSample* sample = gst_app_sink_pull_sample(sink);
        if (!sample) return GST_FLOW_OK;
        if (auto frame = SampleToFrame(sample)) {
            if (!self->infoReady) self->PopulateStreamInfo(sample);
            if (self->onFrame) self->onFrame(std::move(frame));
        }
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    // Mirrors OnNewSample for the preroll path: while PAUSED the appsink holds a
    // prerolled buffer (e.g. the target frame after a paused seek) and emits
    // new-preroll instead of new-sample. A buffer is delivered through preroll
    // OR sample, never both, so this can't double-deliver.
    static GstFlowReturn OnNewPreroll(GstAppSink* sink, gpointer user) {
        auto* self = static_cast<GstDecodeSession*>(user);
        GstSample* sample = gst_app_sink_pull_preroll(sink);
        if (!sample) return GST_FLOW_OK;
        if (auto frame = SampleToFrame(sample)) {
            if (!self->infoReady) self->PopulateStreamInfo(sample);
            if (self->onFrame) self->onFrame(std::move(frame));
        }
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    void PopulateStreamInfo(GstSample* sample) {
        GstCaps* caps = gst_sample_get_caps(sample);
        GstVideoInfo vinfo;
        if (caps && gst_video_info_from_caps(&vinfo, caps)) {
            streamInfo.width  = GST_VIDEO_INFO_WIDTH(&vinfo);
            streamInfo.height = GST_VIDEO_INFO_HEIGHT(&vinfo);
            int fn = GST_VIDEO_INFO_FPS_N(&vinfo);
            int fd = GST_VIDEO_INFO_FPS_D(&vinfo);
            if (fd > 0) streamInfo.frameRate = static_cast<double>(fn) / fd;
        }
        streamInfo.duration = GetDuration();
        infoReady = true;
        if (onLoaded) onLoaded();
    }

    // Runs on the loop, like OnBus, until the file is open or has failed. Two
    // failures would be waited for in vain otherwise: one that comes before the
    // caller has set onError (it gets the session with the file already being
    // read), and one GStreamer reports nowhere (StillReading).
    static gboolean OnOpening(gpointer user) {
        auto* self = static_cast<GstDecodeSession*>(user);
        if (self->failure.empty()) {
            if (self->opened) return self->listening ? G_SOURCE_REMOVE : G_SOURCE_CONTINUE;
            self->idle = StillReading(self->pipeline) ? 0 : self->idle + 1;
            // Teardown stops the threads too: that is no failure.
            if (self->closing || self->idle < 2) return G_SOURCE_CONTINUE;
            gchar* text = gst_error_get_message(GST_STREAM_ERROR, GST_STREAM_ERROR_DECODE);
            self->failure = text ? text : "GStreamer error";
            g_free(text);
        }
        if (!self->listening) return G_SOURCE_CONTINUE;
        const std::string message = self->failure;
        if (self->onError) self->onError(message);      // may end this session
        return G_SOURCE_REMOVE;
    }

    static gboolean OnBus(GstBus*, GstMessage* msg, gpointer user) {
        auto* self = static_cast<GstDecodeSession*>(user);
        switch (GST_MESSAGE_TYPE(msg)) {
            case GST_MESSAGE_ELEMENT: {
                // Comes before the error, where there is one: with the other
                // track still to play there is none.
                MissingVideoDecoder one;
                if (ReadMissingDecoder(msg, one)) {
                    std::lock_guard<std::mutex> lk(self->missingMutex);
                    self->missing.push_back(std::move(one));
                }
                break;
            }
            case GST_MESSAGE_EOS:
                if (self->looping) {
                    self->Seek(0.0);
                    self->RequestState(GST_STATE_PLAYING);   // defer behind the seek
                } else if (self->onEnded) {
                    self->onEnded();
                }
                break;
            case GST_MESSAGE_ERROR: {
                GError* err = nullptr; gchar* dbg = nullptr;
                gst_message_parse_error(msg, &err, &dbg);
                const std::string message = err && err->message ? err->message : "GStreamer error";
                if (err) g_error_free(err);
                g_free(dbg);
                if (!self->listening) {
                    if (self->failure.empty()) self->failure = message;     // OnOpening passes it on
                    break;
                }
                self->opened = true;        // answered: nothing left for OnOpening
                if (self->onError) self->onError(message);
                break;
            }
            case GST_MESSAGE_CLOCK_LOST:
                // The selected (audio) clock became invalid. The documented
                // recovery is to drop to PAUSED and back to PLAYING so the
                // pipeline re-selects/redistributes a clock.
                if (self->pipeline) {
                    self->SetState(GST_STATE_PAUSED);
                    self->SetState(GST_STATE_PLAYING);
                }
                break;
            case GST_MESSAGE_ASYNC_DONE:
                // Only the whole pipeline's ASYNC_DONE marks a completed seek
                // (child elements post their own, which we must ignore). Release
                // the in-flight slot, or issue the coalesced pending target.
                if (GST_MESSAGE_SRC(msg) == GST_OBJECT(self->pipeline)) {
                    self->opened = true;
                    double next = 0.0; bool issue = false;
                    bool applyState = false; GstState apply = GST_STATE_PAUSED;
                    {
                        std::lock_guard<std::mutex> lk(self->seekMutex);
                        if (self->seekPending) {
                            self->seekPending = false;
                            next = self->pendingSeekSeconds;
                            self->seekIssuedUs = g_get_monotonic_time();  // restart stall window
                            issue = true;          // keep seekInFlight == true
                        } else {
                            self->seekInFlight = false;
                            if (self->statePending) {   // a Play/Pause was deferred
                                self->statePending = false;
                                applyState = true;
                                apply = self->targetState;
                            }
                        }
                    }
                    // Outside the lock: re-issue the coalesced seek, or apply the
                    // play/pause that was deferred until the seek finished.
                    if (issue)           self->DoSeek(next);
                    else if (applyState) self->SetState(apply);
                }
                break;
            default: break;
        }
        return TRUE;
    }

    void Teardown() {
        closing = true;
        // Order matters. (1) Stop dataflow and JOIN the streaming threads first
        // so no appsink callback or bus message can fire into this object during
        // teardown. (2) Only then remove the bus watch, and do it on the loop
        // thread that owns its context (DestroyBusSource) — tearing the GSource
        // down from the UI thread while the loop iterates the context corrupts
        // GLib's source list. (3) Finally drop the refs.
        if (pipeline) {
            gst_element_set_state(pipeline, GST_STATE_NULL);
            gst_element_get_state(pipeline, nullptr, nullptr, GST_CLOCK_TIME_NONE);
        }
        if (openingSource) { DestroyBusSource(openingSource); openingSource = nullptr; }
        if (busSource) { DestroyBusSource(busSource); busSource = nullptr; }
        if (pipeline) {
            gst_object_unref(pipeline);   // also drops the embedded appsink
            pipeline = nullptr;
            appsink = nullptr;
        }
        if (bus) { gst_object_unref(bus); bus = nullptr; }
    }

    std::string sourceUri;
    VideoDecodeOptions opts;
    GstElement* pipeline = nullptr;
    GstElement* appsink = nullptr;
    GstBus* bus = nullptr;
    GSource* busSource = nullptr;
    VideoStreamInfo streamInfo;
    std::atomic<bool> infoReady{false};

    // Opening (OnOpening). The caller sets its callbacks and then calls the
    // session, so from its first call on they may be used. The other three
    // belong to the loop's thread.
    static constexpr guint kOpeningStepMs = 50;
    GSource* openingSource = nullptr;
    std::atomic<bool> listening{false};
    std::atomic<bool> closing{false};
    bool        opened = false;
    int         idle = 0;
    std::string failure;

    mutable std::mutex missingMutex;
    std::vector<MissingVideoDecoder> missing;       // written by the loop's thread

    bool   looping = false;
    gdouble rate = 1.0;

    // Seek serialization: a flushing seek must not be issued while a previous
    // one is still settling (ASYNC_DONE not yet received). Overlapping flushing
    // seeks corrupt the pipeline base-time/clock and wedge the appsink so it
    // stops emitting new-sample. Keep at most one seek in flight; coalesce rapid
    // scrub-drag seeks to the latest target and issue it on ASYNC_DONE.
    // Play/pause requests are also deferred behind an in-flight seek (see
    // RequestState) and applied from the ASYNC_DONE handler, so a Play issued
    // mid-seek can't race the flush and trigger fast catch-up playback.
    static constexpr gint64 kSeekStallUs = 2500000;  // 2.5s: lost-ASYNC_DONE watchdog window
    std::mutex seekMutex;
    bool       seekInFlight = false;   // a flushing seek awaits ASYNC_DONE
    bool       seekPending  = false;   // a newer seek target arrived mid-flight
    double     pendingSeekSeconds = 0.0;
    gint64     seekIssuedUs = 0;       // monotonic time the in-flight seek was issued
    GstState   targetState  = GST_STATE_PAUSED;  // latest requested play/pause state
    bool       statePending = false;             // a state change deferred behind a seek
};

// ---- Capture session (camera + optional mic → tee → preview + file) -------

class GstCaptureSession : public IVideoCaptureSession {
public:
    explicit GstCaptureSession(const VideoCaptureParams& p) : params(p) {}
    ~GstCaptureSession() override { Close(); }

    bool Open() override {
        if (pipeline) return true;

        std::string dev = params.cameraId.empty() ? "" : (" device=" + params.cameraId);

        // The record branch (valve → encoder → muxer → filesink) is only built
        // when an output path is set. A filesink with an empty location fails its
        // READY→PAUSED open(); for a live source that failure arrives async (so
        // set_state(PLAYING) still returns non-FAILURE) and leaves the record
        // branch wedged — no preview frames, and a subsequent EOS deadlocks on the
        // stream lock held by the stuck branch. So a path-less open() (e.g. the
        // page-load still/live preview before a file is chosen) builds a
        // preview-only pipeline; recording rebuilds with the record branch once a
        // path is known (see UltraCanvasVideoRecorder::Start()).
        const bool wantRecord = !params.outputPath.empty();

        // Source caps: constrain the camera to a mode whose height is at most the
        // requested height, and DON'T pin an exact width×height. videoconvert only
        // changes pixel format, not resolution, so a hard "width=W,height=H" pin
        // (the old code) demands an exact mode the device may not have — a webcam
        // that lacks 1280x720 (e.g. UVC cams offering only 1280x1024 and 640x480)
        // then fails caps negotiation and delivers zero frames (preview stuck on
        // "Starting camera...", 0-byte recording). A height range keeps the intent
        // ("up to H") while letting v4l2src fixate to its largest supported mode
        // ≤ H: cameras with real 720p still get 1280x720; others fall back to e.g.
        // 640x480@30 — which also skips slow high-res modes (1280x1024 is often
        // only ~9fps). The appsink/encoder take whatever size results (SampleToFrame
        // reads the real dimensions; the UI scales to fit), so nothing downstream
        // needs a fixed resolution.
        std::string desc =
            "v4l2src" + dev + " ! video/x-raw,height=[1," +
            std::to_string(params.height) + "] ! videoconvert";

        if (wantRecord) {
            std::string enc = EncoderFor(params.codec);
            std::string mux = MuxerFor(params.container);
            desc +=
                " ! tee name=t "
                "t. ! queue ! videoconvert ! video/x-raw,format=BGRA ! "
                "appsink name=preview emit-signals=true sync=false max-buffers=2 drop=true "
                "t. ! queue ! valve name=recvalve drop=true ! videoconvert ! " + enc +
                " ! " + mux + " name=mux ! filesink name=fsink location=\"" + params.outputPath + "\"";
            if (params.captureAudio) {
                desc += " autoaudiosrc ! queue ! audioconvert ! voaacenc ! mux.";
            }
        } else {
            // Preview only — no file is written until a recording is (re)opened.
            desc +=
                " ! video/x-raw,format=BGRA ! "
                "appsink name=preview emit-signals=true sync=false max-buffers=2 drop=true";
        }

        GError* err = nullptr;
        pipeline = gst_parse_launch(desc.c_str(), &err);
        if (!pipeline) {
            if (onError) onError(err ? err->message : "Failed to build capture pipeline");
            if (err) g_error_free(err);
            return false;
        }

        GstElement* preview = gst_bin_get_by_name(GST_BIN(pipeline), "preview");
        if (preview) {
            g_signal_connect(preview, "new-sample",
                             G_CALLBACK(&GstCaptureSession::OnPreview), this);
            gst_object_unref(preview);
        }
        recValve = gst_bin_get_by_name(GST_BIN(pipeline), "recvalve");

        bus = gst_element_get_bus(pipeline);
        // Attach to our private context, not GTK's default one (see GstRuntime).
        busSource = gst_bus_create_watch(bus);
        g_source_set_callback(busSource, (GSourceFunc)&GstCaptureSession::OnBus, this, nullptr);
        g_source_attach(busSource, Runtime().Context());

        if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
            if (onError) onError("Failed to start camera preview");
            Close();
            return false;
        }
        opened = true;
        return true;
    }

    void Close() override {
        recording = false;
        // Stop dataflow + join streaming threads first, then remove the bus
        // watch on its owning loop thread (see DestroyBusSource), then drop refs.
        if (pipeline) {
            gst_element_set_state(pipeline, GST_STATE_NULL);
            gst_element_get_state(pipeline, nullptr, nullptr, GST_CLOCK_TIME_NONE);
        }
        if (busSource) { DestroyBusSource(busSource); busSource = nullptr; }
        if (recValve) { gst_object_unref(recValve); recValve = nullptr; }
        if (pipeline) {
            gst_object_unref(pipeline);
            pipeline = nullptr;
        }
        if (bus) { gst_object_unref(bus); bus = nullptr; }
        opened = false;
    }

    bool IsOpen() const override { return opened; }

    bool Start() override {
        if (!opened && !Open()) return false;
        // No record branch means this session was opened preview-only (no output
        // path). The caller must reopen with a path before recording.
        if (!recValve) {
            if (onError) onError("No output file set for recording");
            return false;
        }
        g_object_set(recValve, "drop", FALSE, nullptr);
        recording = true;
        startTime = g_get_monotonic_time();
        if (onStarted) onStarted();
        return true;
    }
    bool Pause() override {
        if (recValve) g_object_set(recValve, "drop", TRUE, nullptr);
        return true;
    }
    bool Resume() override {
        if (recValve) g_object_set(recValve, "drop", FALSE, nullptr);
        return true;
    }
    bool Stop() override {
        if (!recording) return false;
        recording = false;
        // Finalize the file. Push EOS through the *whole* pipeline (injected at the
        // live source, it flows down through the encoder + muxer to the filesink);
        // the muxer writes its header/index only on EOS, so the captured bytes
        // become a valid file only after EOS has reached the sinks. Then wait
        // (bounded) for the pipeline's EOS bus message before tearing down: Close()
        // sets the pipeline to NULL, which without the wait would truncate the
        // muxer mid-write and leave a 0-byte / unplayable file. The valve is left
        // open so the last buffers + EOS drain through the record branch.
        if (pipeline) {
            { std::lock_guard<std::mutex> lk(eosMutex); eosSeen = false; }
            gst_element_send_event(pipeline, gst_event_new_eos());
            std::unique_lock<std::mutex> lk(eosMutex);
            eosCv.wait_for(lk, std::chrono::seconds(5), [this] { return eosSeen; });
        }
        // Tear the pipeline down (flushes + closes the file, releases the camera).
        // The next Start() reopens a fresh pipeline for the next take.
        Close();
        if (onStopped) onStopped();
        return true;
    }

    double GetElapsed() const override {
        if (!recording) return 0.0;
        return static_cast<double>(g_get_monotonic_time() - startTime) / 1e6;
    }
    const VideoCaptureParams& GetParams() const override { return params; }

private:
    static std::string EncoderFor(VideoCodec c) {
        switch (c) {
            case VideoCodec::H265: return "x265enc";
            case VideoCodec::VP8:  return "vp8enc";
            case VideoCodec::VP9:  return "vp9enc";
            case VideoCodec::MJPEG:return "jpegenc";
            case VideoCodec::H264:
            default:               return "x264enc tune=zerolatency";
        }
    }
    static std::string MuxerFor(VideoContainer c) {
        switch (c) {
            case VideoContainer::MKV:  return "matroskamux";
            case VideoContainer::WebM: return "webmmux";
            case VideoContainer::MOV:  return "qtmux";
            case VideoContainer::AVI:  return "avimux";
            case VideoContainer::MP4:
            default:                   return "mp4mux";
        }
    }

    static GstFlowReturn OnPreview(GstAppSink* sink, gpointer user) {
        auto* self = static_cast<GstCaptureSession*>(user);
        GstSample* sample = gst_app_sink_pull_sample(sink);
        if (!sample) return GST_FLOW_OK;
        if (auto frame = SampleToFrame(sample)) {
            if (self->onPreviewFrame) self->onPreviewFrame(std::move(frame));
        }
        gst_sample_unref(sample);
        return GST_FLOW_OK;
    }

    // Wake a Stop() that is waiting for the file to finalize.
    void SignalEos() {
        { std::lock_guard<std::mutex> lk(eosMutex); eosSeen = true; }
        eosCv.notify_all();
    }

    static gboolean OnBus(GstBus*, GstMessage* msg, gpointer user) {
        auto* self = static_cast<GstCaptureSession*>(user);
        switch (GST_MESSAGE_TYPE(msg)) {
            case GST_MESSAGE_ERROR: {
                GError* err = nullptr; gchar* dbg = nullptr;
                gst_message_parse_error(msg, &err, &dbg);
                if (self->onError) self->onError(err ? err->message : "GStreamer capture error");
                if (err) g_error_free(err);
                g_free(dbg);
                // An error means EOS will never complete — release a waiting Stop()
                // so finalization can't hang past the timeout.
                self->SignalEos();
                break;
            }
            case GST_MESSAGE_EOS:
                // The pipeline finished draining EOS: the muxer has written its
                // trailer and the filesink has all the bytes. Safe to tear down.
                self->SignalEos();
                break;
            default: break;
        }
        return TRUE;
    }

    VideoCaptureParams params;
    GstElement* pipeline = nullptr;
    GstElement* recValve = nullptr;
    GstBus* bus = nullptr;
    GSource* busSource = nullptr;
    bool opened = false;
    std::atomic<bool> recording{false};
    gint64 startTime = 0;

    // Stop() finalization: it sends EOS and blocks on eosCv until OnBus reports the
    // pipeline's EOS (or an error), so the muxer finishes writing before teardown.
    std::mutex eosMutex;
    std::condition_variable eosCv;
    bool eosSeen = false;
};

// ---- Backend --------------------------------------------------------------

class GstBackend : public IVideoBackend {
public:
    bool Initialize() override {
        if (!Runtime().Start()) return false;
        gst_pb_utils_init();        // the names of the codecs, in the user's language
        return true;
    }
    void Shutdown() override { Runtime().Stop(); }
    std::string GetName() const override { return "gstreamer"; }

    std::vector<VideoDeviceInfo> ListCameras() override {
        std::vector<VideoDeviceInfo> out;
        GstDeviceMonitor* mon = gst_device_monitor_new();
        gst_device_monitor_add_filter(mon, "Video/Source", nullptr);
        if (gst_device_monitor_start(mon)) {
            GList* devs = gst_device_monitor_get_devices(mon);
            bool first = true;
            for (GList* l = devs; l != nullptr; l = l->next) {
                auto* dev = static_cast<GstDevice*>(l->data);
                VideoDeviceInfo info;
                gchar* name = gst_device_get_display_name(dev);
                info.name = name ? name : "Camera";
                g_free(name);
                // V4L2 device path lives in the props structure.
                GstStructure* props = gst_device_get_properties(dev);
                if (props) {
                    const gchar* path = gst_structure_get_string(props, "device.path");
                    if (path) info.id = path;
                    gst_structure_free(props);
                }
                info.isDefault = first;
                first = false;
                out.push_back(std::move(info));
                gst_object_unref(dev);
            }
            g_list_free(devs);
            gst_device_monitor_stop(mon);
        }
        gst_object_unref(mon);
        return out;
    }

    VideoDeviceInfo GetDefaultCamera() override {
        auto cams = ListCameras();
        return cams.empty() ? VideoDeviceInfo{} : cams.front();
    }

    // Linux/V4L2 has no per-process camera permission gate.
    CameraPermission GetCameraPermission() override { return CameraPermission::Granted; }
    void RequestCameraPermission(std::function<void(bool)> cb) override { if (cb) cb(true); }

    std::vector<MediaFormatSupport> CheckFormats() override {
        if (!Runtime().Start()) return {};
        gst_update_registry();
        GList* readers = gst_element_factory_list_get_elements(
            GST_ELEMENT_FACTORY_TYPE_DECODER | GST_ELEMENT_FACTORY_TYPE_DEMUXER, GST_RANK_MARGINAL);
        std::vector<MediaFormatSupport> out;
        for (const MediaKind& kind : MediaKinds()) {
            MediaFormatSupport& row = out.emplace_back();
            row.sound = kind.sound;
            row.name = kind.name;
            row.files = kind.files;
            for (const Need& need : kind.needs) {
                GstCaps* caps = gst_caps_from_string(need.caps);
                bool here;
                if (need.plugin) {
                    GstPlugin* plugin = gst_registry_find_plugin(gst_registry_get(), need.plugin);
                    here = plugin != nullptr;
                    if (plugin) gst_object_unref(plugin);
                } else {
                    GList* fitting = gst_element_factory_list_filter(readers, caps, GST_PAD_SINK, FALSE);
                    here = fitting != nullptr;
                    gst_plugin_feature_list_free(fitting);
                }
                if (!here) {
                    MissingVideoDecoder lack{ std::strncmp(need.caps, "audio/", 6) == 0, FormatName(caps), GStreamerPackageFor(caps) };
                    const bool said = std::any_of(row.missing.begin(), row.missing.end(), [&lack](const MissingVideoDecoder& m) {
                        return m.format == lack.format && m.broughtBy == lack.broughtBy;
                    });
                    if (!said) row.missing.push_back(std::move(lack));
                }
                gst_caps_unref(caps);
            }
        }
        gst_plugin_feature_list_free(readers);
        return out;
    }

    std::unique_ptr<IVideoDecodeSession> OpenDecoder(const std::string& source,
                                                     const VideoDecodeOptions& opts) override {
        auto s = std::make_unique<GstDecodeSession>(source, opts);
        if (!s->Build()) return nullptr;
        return s;
    }
    std::unique_ptr<IVideoCaptureSession> OpenCapture(const VideoCaptureParams& p) override {
        return std::make_unique<GstCaptureSession>(p);
    }

    UCVideoFramePtr GrabThumbnail(const std::string& source,
                                 const VideoThumbnailRequest& req) override {
        return GstGrabThumbnail(source, req);
    }
};

} // namespace

IVideoBackend* GetNullVideoBackend();   // from VideoBackendNull.cpp

IVideoBackend* GetVideoBackend() {
    static GstBackend backend;
    static IVideoBackend* selected =
        backend.Initialize() ? static_cast<IVideoBackend*>(&backend)
                             : GetNullVideoBackend();
    return selected;
}

} // namespace UltraCanvas

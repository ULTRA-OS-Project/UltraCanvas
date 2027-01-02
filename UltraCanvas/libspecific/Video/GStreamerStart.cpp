// libspecific/Video/GStreamerStart.cpp
// Starts GStreamer with the codecs that came with the framework.
//
// Every audio and video codec of GStreamer is a plug-in, and a plug-in only
// loads into a GStreamer of its own version or a newer one. The Linux packages
// and the Linux SDK bring the GStreamer they were built with, so on a newer
// distribution none of the installed plug-ins loaded and no .m4a and no video
// played, whatever was installed - and on Fedora, Arch and openSUSE it did not
// even look in the right folder. They therefore carry the matching plug-ins in
// gstreamer-1.0/ beside libUltraCanvas.so, and this file points GStreamer at
// them. It is done here and not in a launcher: an application built with the
// SDK has none.
//
// GStreamer takes the folder from environment variables only. They are there
// while it starts and gone again after: a program this one opens (a video
// player, say) has a GStreamer and codecs of its own, and with these it would
// look in our folder instead of its own.
//
// StartReading, StillReading and WaitUntilStarted are for damaged files, which
// GStreamer's decodebin does not always end: on a busy computer one held the
// application up for ten seconds, or for good.
// Author: UltraCanvas Framework

#include "GStreamerStart.h"

#include <gst/pbutils/pbutils.h>

#include <dlfcn.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

extern char** environ;

namespace UltraCanvas {

namespace {

using Variables = std::vector<std::pair<std::string, std::string>>;

std::atomic<bool> systemPlugins{true};      // OwnPlugins says otherwise

// The path with its links followed; empty when there is no such file.
std::string RealPath(const std::string& path) {
    char* real = ::realpath(path.c_str(), nullptr);
    if (!real) return {};
    std::string out(real);
    std::free(real);
    return out;
}

// The folder libUltraCanvas.so was loaded from (the program's own, in a
// static build).
std::string FolderOfCore() {
    Dl_info info{};
    if (!::dladdr(reinterpret_cast<const void*>(&RealPath), &info) || !info.dli_fname) return {};
    const std::string file = RealPath(info.dli_fname);
    const size_t slash = file.find_last_of('/');
    return slash == std::string::npos ? std::string() : file.substr(0, slash);
}

// Set under GStreamer's versioned or its plain name - by the person, who keeps
// it. An empty value counts: it tells GStreamer to look nowhere.
bool Chosen(const std::string& name) {
    return std::getenv((name + "_1_0").c_str()) || std::getenv(name.c_str());
}

// Of which GStreamer the library `path` is: libgstreamer-1.0.so.0.2003.0 is
// 1.20.3, so 20. -1 when the name does not say.
int MinorVersionOf(const std::string& path) {
    static const std::string kName = "/libgstreamer-1.0.so.0.";
    const size_t at = path.rfind(kName);
    if (at == std::string::npos) return -1;
    const int number = std::atoi(path.c_str() + at + kName.size());
    return number > 0 ? number / 100 : -1;
}

// What GStreamer has to be told to use the plug-ins beside the core; empty
// where there are none, as in a build from source or a distribution's package:
// it finds the system's by itself.
Variables OwnPlugins() {
    const std::string core = FolderOfCore();
    const std::string own = core + "/gstreamer-1.0";
    if (core.empty() || ::access((own + "/libgstcoreelements.so").c_str(), R_OK) != 0) return {};

    utsname machine{};
    ::uname(&machine);
    const std::string systemFolders[] = { std::string("/usr/lib/") + machine.machine + "-linux-gnu",
                                          "/usr/lib64", "/usr/lib" };
    for (const std::string& folder : systemFolders) {
        if (RealPath(folder) == core) return {};
    }

    guint major = 0, minor = 0, micro = 0, nano = 0;
    gst_version(&major, &minor, &micro, &nano);

    Variables out;
    if (!Chosen("GST_PLUGIN_SYSTEM_PATH")) {
        std::string path = own;
        systemPlugins = false;
        // The system's plug-ins after these (hardware decoders, more codecs),
        // where its GStreamer is of the running version: those load.
        for (const std::string& folder : systemFolders) {
            if (MinorVersionOf(RealPath(folder + "/libgstreamer-1.0.so.0")) != static_cast<int>(minor)) continue;
            if (::access((folder + "/gstreamer-1.0").c_str(), R_OK) != 0) continue;
            path += ":" + folder + "/gstreamer-1.0";
            systemPlugins = true;
            break;
        }
        out.emplace_back("GST_PLUGIN_SYSTEM_PATH_1_0", path);
    }
    // Looks at a plug-in in a process of its own, so that one that crashes
    // does not take the application with it.
    const std::string scanner = own + "/gst-plugin-scanner";
    if (!Chosen("GST_PLUGIN_SCANNER") && ::access(scanner.c_str(), X_OK) == 0)
        out.emplace_back("GST_PLUGIN_SCANNER_1_0", scanner);
    // The list of what each plug-in offers, for this folder alone: two folders
    // sharing one file read every plug-in again at each change between them.
    if (!Chosen("GST_REGISTRY")) {
        const char* cache = std::getenv("XDG_CACHE_HOME");
        const char* home = std::getenv("HOME");
        std::string folder;
        if (cache && *cache) folder = cache;
        else if (home && *home) folder = std::string(home) + "/.cache";
        if (!folder.empty()) {
            uint32_t hash = 2166136261u;                      // FNV-1a
            for (const char c : own) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
            char name[96];
            std::snprintf(name, sizeof name, "/ultracanvas/gstreamer-1.%u-%.32s-%08x.bin",
                          minor, machine.machine, hash);
            out.emplace_back("GST_REGISTRY_1_0", folder + name);
        }
    }
    return out;
}

bool Start() {
    const Variables variables = OwnPlugins();
    if (variables.empty()) return gst_init_check(nullptr, nullptr, nullptr);

    // Not setenv: it may move the list while another thread reads it, and
    // that thread then reads freed memory. A list of our own takes its place,
    // whole, and is never freed.
    auto* text = new std::vector<std::string>;
    for (const auto& [name, value] : variables) text->push_back(name + "=" + value);
    auto* list = new std::vector<char*>;
    for (std::string& line : *text) list->push_back(line.data());
    char** const before = environ;
    for (char** entry = before; entry && *entry; ++entry) list->push_back(*entry);
    list->push_back(nullptr);
    environ = list->data();

    const bool started = gst_init_check(nullptr, nullptr, nullptr);

    if (environ == list->data()) {
        environ = before;
    } else {
        // Something called setenv meanwhile and so has a copy of ours.
        for (const auto& [name, value] : variables) ::unsetenv(name.c_str());
    }
    return started;
}

// The source's pad, held while the pipeline starts.
struct HeldPad {
    GstPad* pad = nullptr;
    gulong probe = 0;
};

// uridecodebin's "source-setup", raised inside the state change: the source is
// there and has read nothing yet. A source without a pad of its own yet (some
// network streams) starts as it always did.
void HoldSource(GstElement*, GstElement* source, gpointer user) {
    auto* held = static_cast<HeldPad*>(user);
    GstPad* pad = held->pad ? nullptr : gst_element_get_static_pad(source, "src");
    if (!pad) return;
    held->pad = pad;
    held->probe = gst_pad_add_probe(
        pad, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_PULL |
                                          GST_PAD_PROBE_TYPE_PUSH | GST_PAD_PROBE_TYPE_BUFFER),
        [](GstPad*, GstPadProbeInfo*, gpointer) { return GST_PAD_PROBE_OK; }, nullptr, nullptr);
}

// How often a part asked for what lies behind the end of its file.
struct PastEnd {
    gint64 size = 0;
    int asked = 0;
};
// One that means to stop does after a few.
constexpr int kPastEndLimit = 50;

// libav's readers of Musepack, Monkey's Audio and others do not take the end for
// an answer and ask for good: a .mpc with a tag behind the music, which most
// have, never came to its end. An error they do take, and end as they should.
GstPadProbeReturn EndAtEnd(GstPad* sink, GstPadProbeInfo* info, gpointer user) {
    auto* file = static_cast<PastEnd*>(user);
    if (file->size == 0 && !gst_pad_peer_query_duration(sink, GST_FORMAT_BYTES, &file->size)) file->size = -1;
    if (file->size <= 0 || info->offset == GST_BUFFER_OFFSET_NONE ||
        info->offset < static_cast<guint64>(file->size) || ++file->asked <= kPastEndLimit)
        return GST_PAD_PROBE_PASS;
    GST_PAD_PROBE_INFO_FLOW_RETURN(info) = GST_FLOW_ERROR;
    return GST_PAD_PROBE_HANDLED;
}

// "deep-element-added" of a pipeline. A part that only cuts a tag off is left
// out: it stands between the file and the one that takes the music apart.
void WatchForEnd(GstBin*, GstBin*, GstElement* part, gpointer) {
    const gchar* kind = gst_element_get_metadata(part, GST_ELEMENT_METADATA_KLASS);
    if (!kind || !std::strstr(kind, "Demuxer") || std::strstr(kind, "Metadata")) return;
    GstPad* pad = gst_element_get_static_pad(part, "sink");
    if (!pad) return;
    gst_pad_add_probe(pad, static_cast<GstPadProbeType>(GST_PAD_PROBE_TYPE_BLOCK | GST_PAD_PROBE_TYPE_PULL), EndAtEnd,
                      new PastEnd, [](gpointer file) { delete static_cast<PastEnd*>(file); });
    gst_object_unref(pad);
}

} // namespace

bool UsesSystemPlugins() { return systemPlugins; }

GstStateChangeReturn StartReading(GstElement* pipeline, GstElement* decoder, GstState state) {
    g_signal_connect(pipeline, "deep-element-added", G_CALLBACK(WatchForEnd), nullptr);
    HeldPad held;
    const gulong handler = g_signal_connect(decoder, "source-setup", G_CALLBACK(HoldSource), &held);
    const GstStateChangeReturn result = gst_element_set_state(pipeline, state);
    g_signal_handler_disconnect(decoder, handler);
    if (held.pad) {
        if (held.probe) gst_pad_remove_probe(held.pad, held.probe);
        gst_object_unref(held.pad);
    }
    return result;
}

bool StillReading(GstElement* pipeline) {
    // A thread that reads or decodes is the task of a pad, and pauses when it
    // has nothing left to do. Sources and demuxers of network streams (RTSP,
    // HLS, DASH) also have threads no pad shows: those are never called done.
    bool reading = false;
    GstIterator* elements = gst_bin_iterate_recurse(GST_BIN(pipeline));
    GValue value = G_VALUE_INIT;
    for (bool more = true; more;) {
        switch (gst_iterator_next(elements, &value)) {
            case GST_ITERATOR_OK: {
                auto* element = GST_ELEMENT(g_value_get_object(&value));
                const gchar* kind = gst_element_get_metadata(element, GST_ELEMENT_METADATA_KLASS);
                if (kind && (std::strstr(kind, "Network") || std::strstr(kind, "Adaptive"))) reading = true;
                GST_OBJECT_LOCK(element);
                for (GList* pad = element->pads; pad && !reading; pad = pad->next)
                    reading = gst_pad_get_task_state(GST_PAD(pad->data)) == GST_TASK_STARTED;
                GST_OBJECT_UNLOCK(element);
                g_value_reset(&value);
                more = !reading;
                break;
            }
            case GST_ITERATOR_RESYNC:
                gst_iterator_resync(elements);      // parts came or went: from the start
                break;
            default:
                more = false;
        }
    }
    g_value_unset(&value);
    gst_iterator_free(elements);
    return reading;
}

bool WaitUntilStarted(GstElement* pipeline, GstClockTime longest) {
    constexpr GstClockTime kStep = 20 * GST_MSECOND;
    GstBus* bus = gst_element_get_bus(pipeline);
    bool started = false;
    int idle = 0;
    for (GstClockTime waited = 0; waited < longest; waited += kStep) {
        const GstStateChangeReturn state = gst_element_get_state(pipeline, nullptr, nullptr, kStep);
        started = state == GST_STATE_CHANGE_SUCCESS;
        if (state != GST_STATE_CHANGE_ASYNC) break;
        GstMessage* error = bus ? gst_bus_pop_filtered(bus, GST_MESSAGE_ERROR) : nullptr;
        if (error) {
            gst_message_unref(error);
            break;
        }
        idle = StillReading(pipeline) ? 0 : idle + 1;
        if (idle > 1) break;
    }
    if (bus) gst_object_unref(bus);
    return started;
}

bool StartGStreamer() {
    static std::once_flag once;
    static bool started = false;
    std::call_once(once, [] {
        // An application that uses GStreamer itself may have started it.
        started = gst_is_initialized() || Start();
        if (started) gst_pb_utils_init();       // the names of the formats, in the user's language
    });
    return started;
}

} // namespace UltraCanvas

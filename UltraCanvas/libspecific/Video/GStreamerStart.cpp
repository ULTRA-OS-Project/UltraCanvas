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
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework

#include "GStreamerStart.h"

#include <gst/gst.h>

#include <dlfcn.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

extern char** environ;

namespace UltraCanvas {

namespace {

using Variables = std::vector<std::pair<std::string, std::string>>;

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
        // The system's plug-ins after these (hardware decoders, more codecs),
        // where its GStreamer is of the running version: those load.
        for (const std::string& folder : systemFolders) {
            if (MinorVersionOf(RealPath(folder + "/libgstreamer-1.0.so.0")) != static_cast<int>(minor)) continue;
            if (::access((folder + "/gstreamer-1.0").c_str(), R_OK) != 0) continue;
            path += ":" + folder + "/gstreamer-1.0";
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

} // namespace

bool StartGStreamer() {
    // An application that uses GStreamer itself may have started it.
    if (gst_is_initialized()) return true;
    static std::once_flag once;
    static bool started = false;
    std::call_once(once, [] { started = Start(); });
    return started;
}

} // namespace UltraCanvas

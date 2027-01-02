// libspecific/Video/GStreamerPackages.cpp
// GStreamer comes in sets of plug-ins, a package each, and which one reads a
// format is not something it says when it is missing. This is the list: the
// file types first, then the streams inside them, by GStreamer's own names.
//
// Made from what the sets register (their decoders and demuxers of 1.24, with
// a rank at which playbin takes them). Debian's package lists say it too
// (Gstreamer-Decoders), but count the parsers in, which only find the frames:
// by them plugins-good would play AC-3. Where two sets read a type, the one
// named is the one usually installed.
// Author: UltraCanvas Framework

#include "GStreamerPackages.h"
#include "GStreamerStart.h"

#include <gst/pbutils/pbutils.h>

#include <atomic>
#include <cstring>
#include <unistd.h>

namespace UltraCanvas {

namespace {

struct PluginSet {
    const char* name;
    const char* plugin;     // one that is always in it: here, the set is here
    const char* reads;      // caps
};

// Asked from the top.
const PluginSet kSets[] = {
    { "plugins-base", "ogg",
      "application/ogg; video/ogg; audio/ogg; video/x-theora; audio/x-vorbis; audio/x-opus" },

    { "plugins-good", "isomp4",
      "video/quicktime; video/mj2; application/x-3gp; audio/x-m4a; "
      "video/x-matroska; video/x-matroska-3d; audio/x-matroska; video/webm; audio/webm; "
      "video/x-msvideo; video/x-flv; video/x-fli; video/x-dv; "
      "application/x-apetag; audio/x-wav; audio/x-rf64; audio/x-au; "
      "video/x-vp8; video/x-vp9; image/jpeg; image/png; "
      "audio/mpeg, mpegversion=(int)1; audio/x-flac; audio/x-speex; audio/x-wavpack; "
      "audio/x-alaw; audio/x-mulaw; audio/x-amr-nb-sh; audio/x-amr-wb-sh" },

    { "libav", "libav",
      "application/gxf; video/x-ivf; video/x-nsv; video/x-pva; video/x-4xm; "
      "audio/x-aiff; audio/x-voc; audio/x-ttafile; application/x-ape; "
      "video/x-h264; video/x-h265; video/mpeg, systemstream=(boolean)false; "
      "video/x-h261; video/x-h263; video/x-intel-h263; video/x-divx; video/x-msmpeg; "
      "video/x-wmv; video/x-pn-realvideo; video/x-svq; video/x-indeo; video/x-cinepak; "
      "video/x-vp3; video/x-vp5; video/x-vp6; video/x-vp6-flash; video/x-vp6-alpha; "
      "video/x-flash-video; video/x-flash-screen; video/x-flash-screen2; "
      "video/x-prores; video/x-dnxhd; video/x-cineform; video/x-apple-intermediate-codec; "
      "video/x-apple-video; video/x-rle; video/x-smc; video/x-qdrw; video/x-mjpeg-b; "
      "video/x-speedhq; video/x-cavs; video/x-amv; video/sp5x; video/x-mxpeg; video/x-mimic; "
      "video/x-msvideocodec; video/x-truemotion; video/x-ultimotion; video/x-xan; "
      "video/x-ati-vcr, vcrversion=(int)1; video/x-asus; video/x-aasc; "
      "video/x-cirrus-logic-accupak; video/x-compressed-yuv; video/x-kmvc; "
      "video/x-ffv; video/x-ffvhuff; video/x-huffyuv; video/x-lagarith; video/x-loco; "
      "video/x-mszh; video/x-fraps; video/x-camstudio; video/x-camtasia; video/x-tscc; "
      "video/x-vmnc; video/x-zmbv; "
      "image/jp2; image/x-jpc; image/x-j2c; image/gif; image/bmp; image/tiff; "
      "audio/mpeg, mpegversion=(int){ 2, 4 }; audio/x-alac; audio/x-ac3; audio/x-eac3; "
      "audio/x-dts; audio/x-true-hd; audio/x-mlp; audio/x-wma; audio/x-wms; audio/x-xma; "
      "audio/x-pn-realaudio; audio/x-sipro; audio/AMR; audio/AMR-WB; audio/x-adpcm; "
      "audio/x-dpcm; audio/x-gsm; audio/ms-gsm; audio/G722; audio/G729; audio/qcelp; "
      "audio/x-nellymoser; audio/x-mace; audio/x-qdm2; audio/x-imc; audio/x-truespeech; "
      "audio/x-voxware; audio/x-musepack; audio/x-tta; audio/x-shorten; audio/x-dsd; "
      "audio/x-smpte-302m; audio/x-dv; audio/x-twin-vq; "
      "audio/x-vnd.sony.atrac1; audio/x-vnd.sony.atrac3" },

    { "plugins-ugly", "asf",
      "video/x-ms-asf; application/vnd.rn-realmedia; application/x-pn-realaudio; "
      "audio/x-lpcm; audio/x-private1-lpcm; audio/x-private2-lpcm; audio/x-private-ts-lpcm; "
      "audio/x-sid" },

    { "plugins-bad", "mpegtsdemux",
      "video/mpegts; video/mpeg, systemstream=(boolean)true; video/x-cdxa; application/mxf; "
      "application/x-hls; application/dash+xml; application/vnd.ms-sstr+xml; "
      "video/x-av1; image/webp; image/x-exr; audio/x-sbc; audio/x-siren; audio/x-mod" },
};

const PluginSet* SetFor(const GstCaps* caps) {
    if (!caps || !gst_is_initialized()) return nullptr;
    for (const PluginSet& set : kSets) {
        GstCaps* reads = gst_caps_from_string(set.reads);
        if (!reads) continue;
        const bool found = gst_caps_can_intersect(caps, reads);
        gst_caps_unref(reads);
        if (found) return &set;
    }
    return nullptr;
}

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

std::atomic<bool> missedOne{false};      // since the plug-ins were listed

} // namespace

bool GStreamerReads(const GstCaps* caps) { return SetFor(caps) != nullptr; }

std::string GStreamerPackageFor(const GstCaps* caps) {
    const PluginSet* set = SetFor(caps);
    if (!set || !UsesSystemPlugins()) return {};
    if (GstPlugin* here = gst_registry_find_plugin(gst_registry_get(), set->plugin)) {
        gst_object_unref(here);
        return {};
    }
    static const bool debian = ::access("/etc/debian_version", F_OK) == 0;
    return std::string(debian ? "gstreamer1.0-" : "gst-") + set->name;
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

bool IsHere(const GStreamerNeed& need) {
    if (need.plugin) {
        GstPlugin* plugin = gst_registry_find_plugin(gst_registry_get(), need.plugin);
        if (plugin) gst_object_unref(plugin);
        return plugin != nullptr;
    }
    GList* readers = gst_element_factory_list_get_elements(
        GST_ELEMENT_FACTORY_TYPE_DECODER | GST_ELEMENT_FACTORY_TYPE_DEMUXER, GST_RANK_MARGINAL);
    GstCaps* caps = gst_caps_from_string(need.caps);
    GList* fitting = gst_element_factory_list_filter(readers, caps, GST_PAD_SINK, FALSE);
    const bool here = fitting != nullptr;
    gst_plugin_feature_list_free(fitting);
    gst_plugin_feature_list_free(readers);
    gst_caps_unref(caps);
    return here;
}

std::vector<GStreamerNeed> NeedsOf(AudioCodecs::PlatformAudio kind) {
    using AudioCodecs::PlatformAudio;
    constexpr const char* kTagAtEnd = "application/x-apetag";       // most files of these have one
    switch (kind) {
        case PlatformAudio::AAC:              return { "audio/x-m4a", "audio/mpeg, mpegversion=(int)4" };
        case PlatformAudio::WindowsMedia:     return { "video/x-ms-asf", "audio/x-wma, wmaversion=(int)2" };
        case PlatformAudio::Matroska:         return { "audio/x-matroska" };
        case PlatformAudio::DolbyDigital:     return { "audio/x-ac3" };
        case PlatformAudio::DolbyDigitalPlus: return { { "audio/x-eac3", "audioparsers" }, "audio/x-eac3" };
        case PlatformAudio::DTS:              return { "audio/x-dts" };
        case PlatformAudio::AMR:              return { { "audio/x-amr-nb-sh", "audioparsers" }, "audio/AMR" };
        case PlatformAudio::AMRWideband:      return { { "audio/x-amr-wb-sh", "audioparsers" }, "audio/AMR-WB" };
        case PlatformAudio::Speex:            return { "application/ogg", "audio/x-speex" };
        case PlatformAudio::WavPack:          return { "audio/x-wavpack" };
        case PlatformAudio::MonkeysAudio:     return { "application/x-ape", kTagAtEnd };
        case PlatformAudio::Musepack:         return { "audio/x-musepack", kTagAtEnd };
        case PlatformAudio::TrueAudio:        return { "audio/x-ttafile", "audio/x-tta" };
        case PlatformAudio::RealAudio:        return { "application/x-pn-realaudio", "audio/x-pn-realaudio, raversion=(int)8" };
        case PlatformAudio::SunAudio:         return { "audio/x-au", "audio/x-mulaw" };
        case PlatformAudio::TrackerMusic:     return { "audio/x-mod" };
    }
    return {};
}

// Not of subtitles, which nothing here shows; some are "application/...", as some
// file types are, and only those are in the list of packages.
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
    if (out.sound || picture) missedOne = true;
    return out.sound || picture;
}

void FindNewDecoders() {
    if (missedOne.exchange(false)) gst_update_registry();
}

} // namespace UltraCanvas

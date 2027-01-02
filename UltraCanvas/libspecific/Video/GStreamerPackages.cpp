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
      "audio/x-wav; audio/x-rf64; audio/x-au; "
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

} // namespace UltraCanvas

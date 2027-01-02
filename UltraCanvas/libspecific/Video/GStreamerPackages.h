// libspecific/Video/GStreamerPackages.h
// What GStreamer lacks to play a file, video or sound, and which package brings
// it (Linux).
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasVideo.h"
#include "../Audio/AudioCodecsExtra.h"

#include <gst/gst.h>

#include <string>
#include <vector>

namespace UltraCanvas {

// True for a file type or a stream one of GStreamer's plug-in sets reads.
bool GStreamerReads(const GstCaps* caps);

// The package to install for it: "gstreamer1.0-libav" on Debian and the systems
// made from it, "gst-libav" elsewhere, GStreamer's own name of the set. Empty
// where none is known to help: no set reads it, the one that does is here
// already, or the program runs on the codecs it brought along alone
// (UsesSystemPlugins).
std::string GStreamerPackageFor(const GstCaps* caps);

// The format's name as a person knows it: "H.264", "Monkey's Audio".
std::string FormatName(const GstCaps* caps);

// What a kind of file has to find here: a type of file, or of the stream in it.
struct GStreamerNeed {
    GStreamerNeed(const char* caps, const char* plugin = nullptr) : caps(caps), plugin(plugin) {}
    const char* caps;
    const char* plugin;     // the one that has to be there, whatever else says it reads this
};
bool IsHere(const GStreamerNeed& need);

// All a kind of sound file needs, the file type first.
std::vector<GStreamerNeed> NeedsOf(AudioCodecs::PlatformAudio kind);

// What GStreamer's "missing-plugin" message is about, when that is the decoder
// of a picture or a sound, or what takes the file itself apart - GStreamer calls
// both a decoder. False for any other message.
bool ReadMissingDecoder(GstMessage* message, MissingVideoDecoder& out);

// GStreamer lists its plug-ins once, when it starts: a decoder installed since
// is not among them. This lists them again, and does nothing until
// ReadMissingDecoder found one missing. Call it before a file is opened.
void FindNewDecoders();

} // namespace UltraCanvas

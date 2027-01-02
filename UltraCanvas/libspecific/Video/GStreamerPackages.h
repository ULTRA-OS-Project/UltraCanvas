// libspecific/Video/GStreamerPackages.h
// Which package brings what GStreamer lacks to play a file (Linux).
// Author: UltraCanvas Framework
#pragma once

#include <gst/gst.h>

#include <string>

namespace UltraCanvas {

// True for a file type or a stream one of GStreamer's plug-in sets reads.
bool GStreamerReads(const GstCaps* caps);

// The package to install for it: "gstreamer1.0-libav" on Debian and the systems
// made from it, "gst-libav" elsewhere, GStreamer's own name of the set. Empty
// where none is known to help: no set reads it, the one that does is here
// already, or the program runs on the codecs it brought along alone
// (UsesSystemPlugins).
std::string GStreamerPackageFor(const GstCaps* caps);

} // namespace UltraCanvas

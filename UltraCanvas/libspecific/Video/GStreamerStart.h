// libspecific/Video/GStreamerStart.h
// The one place that starts GStreamer (Linux). It first looks for codecs of
// the framework's own, beside the core library: see GStreamerStart.cpp.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

namespace UltraCanvas {

// True once GStreamer runs - started here, or by the application before. Call
// it before any other gst_ function; from any thread, as often as you like.
bool StartGStreamer();

} // namespace UltraCanvas

// libspecific/Video/GStreamerStart.h
// The one place that starts GStreamer (Linux). It first looks for codecs of
// the framework's own, beside the core library: see GStreamerStart.cpp. And how
// a pipeline that reads a file to its end is started and waited for, so that a
// damaged file does not hold the application up.
// Author: UltraCanvas Framework
#pragma once

#include <gst/gst.h>

namespace UltraCanvas {

// True once GStreamer runs - started here, or by the application before. Call
// it before any other gst_ function; from any thread, as often as you like.
bool StartGStreamer();

// False where GStreamer runs on the codecs beside the core library alone, the
// system's being for another version: there a codec package the person installs
// changes nothing for this program. Ask once StartGStreamer is through.
bool UsesSystemPlugins();

// gst_element_set_state for a pipeline that reads through `decoder`, a
// uridecodebin: the file is read only once the call is through. Otherwise
// GStreamer's own thread takes a damaged file apart while this one still
// starts the parts, and on a busy computer the two wait for each other for
// good, inside the call. Also ends a part that asks for more behind the file's
// end for good.
GstStateChangeReturn StartReading(GstElement* pipeline, GstElement* decoder, GstState state);

// False once none of the pipeline's threads reads or decodes any more: nothing
// comes after that. Needed because decodebin throws an error away that a part
// reports while decodebin is starting it, so a damaged file may end without an
// error and without an end. Ask twice, a moment apart, and look for what
// arrived in between; not before StartReading is through. Always true for a
// network stream.
bool StillReading(GstElement* pipeline);

// Waits until the pipeline has the state it was asked for. False when it fails,
// when nothing more comes, and at the latest after `longest`.
bool WaitUntilStarted(GstElement* pipeline, GstClockTime longest);

} // namespace UltraCanvas

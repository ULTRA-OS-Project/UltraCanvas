// OS/Linux/Wayland/UltraCanvasWaylandScreenCopy.h
// INTERNAL: the screen's pixels straight from a wlroots compositor
// (wlr-screencopy-unstable-v1), with or without the mouse pointer. What the
// Wayland desktop shell records with; where the compositor has no such
// protocol, the caller asks the screenshot portal.
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasDesktopShell.h"

#include <string>

namespace UltraCanvas {
namespace DesktopShellBackend {
namespace WaylandScreenCopy {

    // Whether the compositor can be asked: it has the protocol, and every
    // monitor says where it lies.
    bool IsAvailable();

    // One rectangle of the whole desktop, in the pixels the portal's
    // screenshot has: the monitors as they are arranged, from the top-left
    // corner of them all, at the largest monitor scale. Clipped to it. False
    // when the compositor cannot be asked or refuses, with `error` set.
    // `offScreen`, when given, says that it was the rectangle: no monitor
    // lies under any of it.
    bool Capture(int x, int y, int width, int height, bool withPointer, DesktopScreenImage& out, std::string& error,
                 bool* offScreen = nullptr);

} // namespace WaylandScreenCopy
} // namespace DesktopShellBackend
} // namespace UltraCanvas

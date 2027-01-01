// OS/Linux/UltraCanvasLinuxDeviceProbes.h
// INTERNAL: the parts of UltraCanvasDesktopShell's device activity that come
// from procfs and sysfs and so owe nothing to the window system - the sound
// cards' streams, the camera and its switch, the battery - shared by the X11 and the Wayland
// backends (UltraCanvasLinuxDesktopShell.cpp, Wayland/UltraCanvasWaylandDesktopShell.cpp).
// Not a public header; applications include UltraCanvasDesktopShell.h.
// Version: 1.2.0 - ReadCameras, SwitchCameras: the USB cameras' `authorized` switch
// Version: 1.1.0 - ProbeBattery: the time to empty and to full; not a peripheral's battery
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasDesktopShell.h"

#include <string>
#include <vector>

namespace UltraCanvas {
namespace DesktopShellBackend {
namespace LinuxProbes {

    // A small text file's contents, trailing white space dropped; "" when
    // it cannot be read.
    std::string ReadTextFile(const std::string& path);
    // The names in a directory, sorted, "." and ".." left out.
    std::vector<std::string> ListDirectory(const std::string& path);

    // /proc/asound/card*/pcm*{c,p}/sub*/status: a running capture stream is
    // the microphone, a running playback stream the speaker.
    void ProbeAudio(DesktopDeviceActivity& activity);
    // A process of the user's holding a /dev/video* descriptor.
    void ProbeCamera(DesktopDeviceActivity& activity);
    // /sys/class/power_supply/*: the first battery's level and state, and
    // how long it lasts (or charges) at the rate it reports. A wireless
    // mouse's or keyboard's battery (scope "Device") is passed over.
    void ProbeBattery(DesktopDeviceActivity& activity);

    // ===== THE CAMERAS' SWITCH =====
    // Where the cameras are looked for; a test gives a tree of its own.
    struct CameraPaths {
        std::string usbDevices = "/sys/bus/usb/devices";
        std::string videoDevices = "/sys/class/video4linux";
        std::string nodes = "/dev";
    };
    // Whether a USB device's descriptors (sysfs's binary `descriptors` file,
    // which is there while the device is switched off too) describe a camera:
    // a video-control interface.
    bool DescriptorsAreCamera(const std::string& descriptors);
    // The USB cameras, and whether the kernel has them switched off
    // (`authorized` 0). A camera connected some other way - a laptop's MIPI
    // module, a Raspberry Pi's ribbon cable - has no such switch, and with
    // one in the computer `switchable` is false: switching the others off
    // would leave a camera on that the desktop calls off.
    DesktopCameras ReadCameras(const CameraPaths& paths = {});
    // Writes the switch, directly where this user may, else through pkexec
    // (the password prompt), and reads it back.
    bool SwitchCameras(bool off, std::string& error, const CameraPaths& paths = {});

} // namespace LinuxProbes
} // namespace DesktopShellBackend
} // namespace UltraCanvas

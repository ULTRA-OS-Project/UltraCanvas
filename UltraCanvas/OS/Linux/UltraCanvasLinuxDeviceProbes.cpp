// OS/Linux/UltraCanvasLinuxDeviceProbes.cpp
// The procfs and sysfs device probes of UltraCanvasDesktopShell on Linux,
// shared by the X11 and the Wayland backends. See the header.
// Version: 1.2.0 - ReadCameras, SwitchCameras: every USB camera off and on by the kernel's
//                  `authorized` switch
// Version: 1.1.0 - the battery's time to empty and to full (energy or charge over the rate);
//                  a peripheral's battery (scope "Device") is not the computer's
// Version: 1.0.0
// Last Modified: 2027-01-01
// Author: UltraCanvas Framework

#include "UltraCanvasLinuxDeviceProbes.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include <dirent.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#if __has_include(<linux/videodev2.h>)
#include <linux/videodev2.h>
#endif

namespace UltraCanvas {
namespace DesktopShellBackend {
namespace LinuxProbes {

    std::string ReadTextFile(const std::string& path) {
        std::ifstream in(PathFromUtf8(path));
        if (!in) return "";
        std::stringstream buffer;
        buffer << in.rdbuf();
        std::string text = buffer.str();
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
        return text;
    }

    std::vector<std::string> ListDirectory(const std::string& path) {
        std::vector<std::string> names;
        DIR* dir = ::opendir(path.c_str());
        if (!dir) return names;
        while (dirent* entry = ::readdir(dir)) {
            const std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            names.push_back(name);
        }
        ::closedir(dir);
        std::sort(names.begin(), names.end());
        return names;
    }

    bool StreamRunning(const std::string& pcmDir) {
        // pcm0c/sub0/status, pcm0c/sub1/status, ...
        for (const std::string& sub : ListDirectory(pcmDir)) {
            if (sub.rfind("sub", 0) != 0) continue;
            const std::string status = ReadTextFile(pcmDir + "/" + sub + "/status");
            if (status.find("state: RUNNING") != std::string::npos) return true;
        }
        return false;
    }

    void ProbeAudio(DesktopDeviceActivity& activity) {
        const std::string root = "/proc/asound";
        bool anyCard = false;
        for (const std::string& card : ListDirectory(root)) {
            if (card.rfind("card", 0) != 0) continue;
            anyCard = true;
            for (const std::string& pcm : ListDirectory(root + "/" + card)) {
                if (pcm.rfind("pcm", 0) != 0 || pcm.size() < 5) continue;
                const char kind = pcm.back();   // 'c' capture, 'p' playback
                if (kind != 'c' && kind != 'p') continue;
                if (!StreamRunning(root + "/" + card + "/" + pcm)) continue;
                if (kind == 'c') activity.microphoneInUse = true;
                else activity.speakerPlaying = true;
            }
        }
        if (!anyCard) {
            activity.warnings.push_back("No sound card is listed under /proc/asound, so the "
                                        "microphone and speaker state is unknown.");
        }
    }

    void ProbeCamera(DesktopDeviceActivity& activity) {
        // Any process of ours with a /dev/video* descriptor. Other users'
        // processes are not readable and cannot open our camera either.
        bool anyDevice = false;
        for (const std::string& dev : ListDirectory("/dev")) {
            if (dev.rfind("video", 0) == 0) { anyDevice = true; break; }
        }
        if (!anyDevice) return;
        const uid_t me = ::getuid();
        for (const std::string& pid : ListDirectory("/proc")) {
            if (pid.empty() || !std::isdigit(static_cast<unsigned char>(pid[0]))) continue;
            const std::string fdDir = "/proc/" + pid + "/fd";
            struct stat st;
            if (::stat(fdDir.c_str(), &st) != 0 || st.st_uid != me) continue;
            DIR* dir = ::opendir(fdDir.c_str());
            if (!dir) continue;
            bool found = false;
            while (dirent* entry = ::readdir(dir)) {
                if (entry->d_name[0] == '.') continue;
                char target[256];
                const std::string link = fdDir + "/" + entry->d_name;
                const ssize_t n = ::readlink(link.c_str(), target, sizeof(target) - 1);
                if (n <= 0) continue;
                target[n] = '\0';
                if (std::strncmp(target, "/dev/video", 10) == 0) { found = true; break; }
            }
            ::closedir(dir);
            if (found) { activity.webcamInUse = true; return; }
        }
    }

    namespace {
        // A sysfs number - a whole one, in micro-units; -1 when the file is
        // missing or holds no number. Negative values come back as they are
        // (a draining current).
        double Number(const std::string& path) {
            const std::string text = ReadTextFile(path);
            if (text.empty()) return -1;
            char* end = nullptr;
            const long long value = std::strtoll(text.c_str(), &end, 10);
            return end == text.c_str() ? -1 : static_cast<double>(value);
        }
    }

    void ProbeBattery(DesktopDeviceActivity& activity) {
        const std::string root = "/sys/class/power_supply";
        for (const std::string& supply : ListDirectory(root)) {
            const std::string dir = root + "/" + supply;
            if (ReadTextFile(dir + "/type") != "Battery") continue;
            // A wireless mouse's or keyboard's battery is not the computer's.
            if (ReadTextFile(dir + "/scope") == "Device") continue;
            const std::string present = ReadTextFile(dir + "/present");
            if (present == "0") continue;
            activity.batteryPresent = true;
            const std::string capacity = ReadTextFile(dir + "/capacity");
            if (!capacity.empty()) {
                try { activity.batteryPercent = std::stoi(capacity); } catch (...) {}
            }
            const std::string status = ReadTextFile(dir + "/status");
            activity.batteryCharging = (status == "Charging" || status == "Full");
            // What is in it over what flows: energy (µWh) over power (µW),
            // or on a battery that counts charge, µAh over µA.
            double now = Number(dir + "/energy_now");
            double full = Number(dir + "/energy_full");
            double rate = Number(dir + "/power_now");
            double least = 100000.0;          // a tenth of a watt: less is no rate to divide by
            if (now < 0 || rate == -1) {
                now = Number(dir + "/charge_now");
                full = Number(dir + "/charge_full");
                rate = Number(dir + "/current_now");
                least = 10000.0;              // 10 mA
            }
            if (rate < 0) rate = -rate;       // some drivers report a draining current as negative
            if (now >= 0 && rate >= least) {
                constexpr double kLongest = 100.0 * 3600.0;   // beyond this the figure means nothing
                if (status == "Discharging") {
                    const double seconds = now / rate * 3600.0;
                    if (seconds <= kLongest) activity.batterySecondsToEmpty = static_cast<int>(seconds);
                } else if (status == "Charging" && full > now) {
                    const double seconds = (full - now) / rate * 3600.0;
                    if (seconds <= kLongest) activity.batterySecondsToFull = static_cast<int>(seconds);
                }
            }
            return;   // the first battery is the one a panel shows
        }
    }


    // ===== THE CAMERAS' SWITCH =====

    bool DescriptorsAreCamera(const std::string& descriptors) {
        // USB descriptors one after the other: the length, the type, then the
        // type's own bytes. An interface (type 4) of class 0x0E, subclass 1
        // is a camera's (or a capture stick's) video control.
        for (size_t at = 0; at + 2 <= descriptors.size();) {
            const size_t length = static_cast<unsigned char>(descriptors[at]);
            if (length < 2 || at + length > descriptors.size()) return false;
            if (static_cast<unsigned char>(descriptors[at + 1]) == 0x04 && length >= 9 &&
                static_cast<unsigned char>(descriptors[at + 5]) == 0x0E &&
                static_cast<unsigned char>(descriptors[at + 6]) == 0x01) {
                return true;
            }
            at += length;
        }
        return false;
    }

    namespace {
        struct UsbCamera {
            std::string authorizedFile;
            std::string name;
            bool off = false;
        };

        std::string ReadBinaryFile(const std::string& path) {
            std::ifstream in(PathFromUtf8(path), std::ios::binary);
            if (!in) return "";
            std::stringstream buffer;
            buffer << in.rdbuf();
            return buffer.str();
        }

        std::vector<UsbCamera> ListUsbCameras(const CameraPaths& paths) {
            std::vector<UsbCamera> cameras;
            for (const std::string& device : ListDirectory(paths.usbDevices)) {
                // "1-4.2" is a device; "usb1" a controller, "1-4:1.0" an interface
                if (device.empty() || !std::isdigit(static_cast<unsigned char>(device[0])) ||
                    device.find(':') != std::string::npos) {
                    continue;
                }
                const std::string dir = paths.usbDevices + "/" + device;
                const std::string authorized = ReadTextFile(dir + "/authorized");
                if (authorized.empty() || !DescriptorsAreCamera(ReadBinaryFile(dir + "/descriptors"))) continue;
                UsbCamera camera;
                camera.authorizedFile = dir + "/authorized";
                camera.name = ReadTextFile(dir + "/product");
                camera.off = authorized == "0";
                cameras.push_back(std::move(camera));
            }
            return cameras;
        }

        // The name of a camera that is on no USB port, "" when there is none.
        // A node is asked what it is only when it hangs on no USB device: a
        // video decoder and a program's virtual camera (v4l2loopback) are
        // nodes like a camera's.
        std::string OtherCamera(const CameraPaths& paths) {
#if defined(VIDIOC_QUERYCAP)
            for (const std::string& node : ListDirectory(paths.videoDevices)) {
                if (node.rfind("video", 0) != 0) continue;
                char device[4096];
                const std::string link = paths.videoDevices + "/" + node;
                if (!::realpath(link.c_str(), device)) continue;
                const std::string place = device;
                if (place.find("/usb") != std::string::npos || place.find("/virtual/") != std::string::npos) continue;
                const int fd = ::open((paths.nodes + "/" + node).c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
                if (fd < 0) continue;
                v4l2_capability capability = {};
                const bool asked = ::ioctl(fd, VIDIOC_QUERYCAP, &capability) == 0;
                ::close(fd);
                if (!asked) continue;
                const uint32_t can = (capability.capabilities & V4L2_CAP_DEVICE_CAPS) ? capability.device_caps
                                                                                     : capability.capabilities;
                if (!(can & (V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_VIDEO_CAPTURE_MPLANE)) ||
                    (can & (V4L2_CAP_VIDEO_M2M | V4L2_CAP_VIDEO_M2M_MPLANE))) {
                    continue;
                }
                const std::string card = reinterpret_cast<const char*>(capability.card);
                return card.empty() ? node : card;
            }
#else
            (void)paths;
#endif
            return "";
        }

        bool WriteSwitch(const std::string& file, const char* value) {
            const int fd = ::open(file.c_str(), O_WRONLY | O_CLOEXEC);
            if (fd < 0) return false;
            const bool written = ::write(fd, value, 1) == 1;
            ::close(fd);
            return written;
        }
    }

    DesktopCameras ReadCameras(const CameraPaths& paths) {
        DesktopCameras out;
        const std::vector<UsbCamera> cameras = ListUsbCameras(paths);
        const std::string other = OtherCamera(paths);
        out.count = static_cast<int>(cameras.size()) + (other.empty() ? 0 : 1);
        if (out.count == 0) {
            out.error = Tr("No camera is connected.");
            return out;
        }
        out.device = cameras.empty() ? other : cameras.front().name;
        if (!other.empty()) {
            out.error = TrF("The camera \"{0}\" isn't connected by USB, so it can't be switched off here.", other);
            return out;
        }
        out.off = std::all_of(cameras.begin(), cameras.end(), [](const UsbCamera& c) { return c.off; });
        const bool writable = std::all_of(cameras.begin(), cameras.end(), [](const UsbCamera& c) {
            return ::access(c.authorizedFile.c_str(), W_OK) == 0;
        });
        if (!writable && !CanLaunchElevated()) {
            out.error = Tr("Switching the camera needs an administrator's rights, and pkexec (polkit), which asks "
                           "for the password, isn't installed.");
            return out;
        }
        out.switchable = true;
        out.asksForPassword = !writable;
        return out;
    }

    bool SwitchCameras(bool off, std::string& error, const CameraPaths& paths) {
        const DesktopCameras state = ReadCameras(paths);
        if (!state.switchable) {
            error = state.error;
            return false;
        }
        const char* const value = off ? "0" : "1";
        std::vector<std::string> argv = {"pkexec", "tee", "--"};
        const size_t own = argv.size();
        for (const UsbCamera& camera : ListUsbCameras(paths)) {
            if (camera.off != off && !WriteSwitch(camera.authorizedFile, value)) argv.push_back(camera.authorizedFile);
        }
        if (argv.size() > own) {
            // `tee` writes its input to each file: one password for them all
            const ProcessOutput run = RunProcessCaptured(argv, {static_cast<unsigned char>(*value)});
            if (!run.started || run.exitCode != 0) {
                // 126: the person closed the prompt; 127: not allowed
                error = run.started && run.exitCode == 126
                            ? Tr("No password was given, so the camera stays as it was.")
                            : Tr("The system refused to switch the camera.");
                return false;
            }
        }
        for (const UsbCamera& camera : ListUsbCameras(paths)) {
            if (camera.off != off) {
                error = Tr("The system refused to switch the camera.");
                return false;
            }
        }
        return true;
    }

} // namespace LinuxProbes

DesktopCameras ReadCameras() { return LinuxProbes::ReadCameras(); }
bool SetCamerasOff(bool off, std::string& error) { return LinuxProbes::SwitchCameras(off, error); }

} // namespace DesktopShellBackend
} // namespace UltraCanvas

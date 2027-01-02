// core/UltraCanvasUtils.h
// Utils
// Author: UltraCanvas Framework

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#include <windowsx.h>  // GET_X_LPARAM, GET_Y_LPARAM macros
#include <shellapi.h>  // ShellExecuteA
#include <shlobj.h>    // SHGetKnownFolderPath
#include "UltraCanvasDebug.h"
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <sys/stat.h>  // UF_HIDDEN
#else
#include <sys/stat.h>
#include <unistd.h>   // readlink; glibc leaks it transitively, musl does not
#include <climits>    // PATH_MAX
#endif

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>   // EM_ASM for OpenURL
#endif

#if !defined(_WIN32) && !defined(_WIN64)
#include <cerrno>
#include <cstring>
#include <csignal>    // blocking SIGPIPE around RunProcessCaptured's writes
#include <fcntl.h>    // O_NONBLOCK on the pipe ends we keep
#include <poll.h>     // pumping the child's pipes without deadlocking
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#if defined(_WIN32) || defined(_WIN64)
#include <thread>     // draining the child's pipes while we write its input
#endif

#include "UltraCanvasUtils.h"
#include "UltraCanvasLaunchScreen.h"
#include <algorithm>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include "UltraCanvasPathUtf8.h"

// ULTRACANVAS_VERSION is defined by UltraCanvas/CMakeLists.txt from the first
// line of Docs/UltraCanvas/CHANGELOG.md, the same line the packaging scripts
// use for the artefact file names — so what the demo app's info window shows
// always matches the build it came from. The fallback only applies to builds
// made outside CMake.
#ifndef ULTRACANVAS_VERSION
#define ULTRACANVAS_VERSION "0.0.0-dev"
#endif

// The library's version for a program that cannot trust the classes yet:
// plain C, a constant string. OS/MSWindows/AppEntry/UltraCanvasWindowsLibraryCheck.cpp
// asks it before main() and refuses to start against another version.
extern "C" const char* UltraCanvas_LibraryVersion() {
    return ULTRACANVAS_VERSION;
}

namespace UltraCanvas {
    const char* versionString = ULTRACANVAS_VERSION;

#if defined(_WIN32) || defined(_WIN64)
    std::wstring Utf8ToWide(const std::string& utf8) {
        if (utf8.empty()) return L"";
        int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                       static_cast<int>(utf8.size()), nullptr, 0);
        if (size <= 0) return L"";
        std::wstring result(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                            static_cast<int>(utf8.size()), &result[0], size);
        return result;
    }

    std::string WideToUtf8(const std::wstring& wide) {
        if (wide.empty()) return "";
        int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                       static_cast<int>(wide.size()),
                                       nullptr, 0, nullptr, nullptr);
        if (size <= 0) return "";
        std::string result(static_cast<size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                            static_cast<int>(wide.size()),
                            &result[0], size, nullptr, nullptr);
        return result;
    }
#endif

    // ToLowerCase / StartsWith / Trim / Split and the Base64 codecs live in
    // UltraCanvasTextUtils.cpp so that headless modules can link them without
    // this file's platform glue.

    Color ParseColor(const std::string &colorStr) {
        if (colorStr.empty() || colorStr == "none") {
            return Colors::Transparent;
        }

        // Convert to lowercase for comparison
        std::string lower = colorStr;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

        // Extended SVG named colors map (includes all SVG 1.1 standard colors)
        static const std::unordered_map<std::string, Color> namedColors = {
                // Basic colors
                {"black", Color(0, 0, 0)},
                {"white", Color(255, 255, 255)},
                {"red", Color(255, 0, 0)},
                {"green", Color(0, 128, 0)},  // Note: SVG "green" is darker than pure green
                {"blue", Color(0, 0, 255)},
                {"yellow", Color(255, 255, 0)},
                {"cyan", Color(0, 255, 255)},
                {"magenta", Color(255, 0, 255)},
                {"gray", Color(128, 128, 128)},
                {"grey", Color(128, 128, 128)},  // Alternative spelling

                // Extended web colors
                {"aliceblue", Color(240, 248, 255)},
                {"antiquewhite", Color(250, 235, 215)},
                {"aqua", Color(0, 255, 255)},
                {"aquamarine", Color(127, 255, 212)},
                {"azure", Color(240, 255, 255)},
                {"beige", Color(245, 245, 220)},
                {"bisque", Color(255, 228, 196)},
                {"blanchedalmond", Color(255, 235, 205)},
                {"blueviolet", Color(138, 43, 226)},
                {"brown", Color(165, 42, 42)},
                {"burlywood", Color(222, 184, 135)},
                {"cadetblue", Color(95, 158, 160)},
                {"chartreuse", Color(127, 255, 0)},
                {"chocolate", Color(210, 105, 30)},
                {"coral", Color(255, 127, 80)},
                {"cornflowerblue", Color(100, 149, 237)},
                {"cornsilk", Color(255, 248, 220)},
                {"crimson", Color(220, 20, 60)},
                {"darkblue", Color(0, 0, 139)},
                {"darkcyan", Color(0, 139, 139)},
                {"darkgoldenrod", Color(184, 134, 11)},
                {"darkgray", Color(169, 169, 169)},
                {"darkgrey", Color(169, 169, 169)},
                {"darkgreen", Color(0, 100, 0)},
                {"darkkhaki", Color(189, 183, 107)},
                {"darkmagenta", Color(139, 0, 139)},
                {"darkolivegreen", Color(85, 107, 47)},
                {"darkorange", Color(255, 140, 0)},
                {"darkorchid", Color(153, 50, 204)},
                {"darkred", Color(139, 0, 0)},
                {"darksalmon", Color(233, 150, 122)},
                {"darkseagreen", Color(143, 188, 143)},
                {"darkslateblue", Color(72, 61, 139)},
                {"darkslategray", Color(47, 79, 79)},
                {"darkslategrey", Color(47, 79, 79)},
                {"darkturquoise", Color(0, 206, 209)},
                {"darkviolet", Color(148, 0, 211)},
                {"deeppink", Color(255, 20, 147)},
                {"deepskyblue", Color(0, 191, 255)},
                {"dimgray", Color(105, 105, 105)},
                {"dimgrey", Color(105, 105, 105)},
                {"dodgerblue", Color(30, 144, 255)},
                {"firebrick", Color(178, 34, 34)},
                {"floralwhite", Color(255, 250, 240)},
                {"forestgreen", Color(34, 139, 34)},
                {"fuchsia", Color(255, 0, 255)},
                {"gainsboro", Color(220, 220, 220)},
                {"ghostwhite", Color(248, 248, 255)},
                {"gold", Color(255, 215, 0)},
                {"goldenrod", Color(218, 165, 32)},
                {"greenyellow", Color(173, 255, 47)},
                {"honeydew", Color(240, 255, 240)},
                {"hotpink", Color(255, 105, 180)},
                {"indianred", Color(205, 92, 92)},
                {"indigo", Color(75, 0, 130)},
                {"ivory", Color(255, 255, 240)},
                {"khaki", Color(240, 230, 140)},
                {"lavender", Color(230, 230, 250)},
                {"lavenderblush", Color(255, 240, 245)},
                {"lawngreen", Color(124, 252, 0)},
                {"lemonchiffon", Color(255, 250, 205)},
                {"lightblue", Color(173, 216, 230)},
                {"lightcoral", Color(240, 128, 128)},
                {"lightcyan", Color(224, 255, 255)},
                {"lightgoldenrodyellow", Color(250, 250, 210)},
                {"lightgray", Color(211, 211, 211)},
                {"lightgrey", Color(211, 211, 211)},
                {"lightgreen", Color(144, 238, 144)},
                {"lightpink", Color(255, 182, 193)},
                {"lightsalmon", Color(255, 160, 122)},
                {"lightseagreen", Color(32, 178, 170)},
                {"lightskyblue", Color(135, 206, 250)},
                {"lightslategray", Color(119, 136, 153)},
                {"lightslategrey", Color(119, 136, 153)},
                {"lightsteelblue", Color(176, 196, 222)},
                {"lightyellow", Color(255, 255, 224)},
                {"lime", Color(0, 255, 0)},
                {"limegreen", Color(50, 205, 50)},
                {"linen", Color(250, 240, 230)},
                {"maroon", Color(128, 0, 0)},
                {"mediumaquamarine", Color(102, 205, 170)},
                {"mediumblue", Color(0, 0, 205)},
                {"mediumorchid", Color(186, 85, 211)},
                {"mediumpurple", Color(147, 112, 219)},
                {"mediumseagreen", Color(60, 179, 113)},
                {"mediumslateblue", Color(123, 104, 238)},
                {"mediumspringgreen", Color(0, 250, 154)},
                {"mediumturquoise", Color(72, 209, 204)},
                {"mediumvioletred", Color(199, 21, 133)},
                {"midnightblue", Color(25, 25, 112)},
                {"mintcream", Color(245, 255, 250)},
                {"mistyrose", Color(255, 228, 225)},
                {"moccasin", Color(255, 228, 181)},
                {"navajowhite", Color(255, 222, 173)},
                {"navy", Color(0, 0, 128)},
                {"oldlace", Color(253, 245, 230)},
                {"olive", Color(128, 128, 0)},
                {"olivedrab", Color(107, 142, 35)},
                {"orange", Color(255, 165, 0)},
                {"orangered", Color(255, 69, 0)},
                {"orchid", Color(218, 112, 214)},
                {"palegoldenrod", Color(238, 232, 170)},
                {"palegreen", Color(152, 251, 152)},
                {"paleturquoise", Color(175, 238, 238)},
                {"palevioletred", Color(219, 112, 147)},
                {"papayawhip", Color(255, 239, 213)},
                {"peachpuff", Color(255, 218, 185)},
                {"peru", Color(205, 133, 63)},
                {"pink", Color(255, 192, 203)},
                {"plum", Color(221, 160, 221)},
                {"powderblue", Color(176, 224, 230)},
                {"purple", Color(128, 0, 128)},
                {"rebeccapurple", Color(102, 51, 153)},
                {"rosybrown", Color(188, 143, 143)},
                {"royalblue", Color(65, 105, 225)},
                {"saddlebrown", Color(139, 69, 19)},
                {"salmon", Color(250, 128, 114)},
                {"sandybrown", Color(244, 164, 96)},
                {"seagreen", Color(46, 139, 87)},
                {"seashell", Color(255, 245, 238)},
                {"sienna", Color(160, 82, 45)},
                {"silver", Color(192, 192, 192)},
                {"skyblue", Color(135, 206, 235)},
                {"slateblue", Color(106, 90, 205)},
                {"slategray", Color(112, 128, 144)},
                {"slategrey", Color(112, 128, 144)},
                {"snow", Color(255, 250, 250)},
                {"springgreen", Color(0, 255, 127)},
                {"steelblue", Color(70, 130, 180)},
                {"tan", Color(210, 180, 140)},
                {"teal", Color(0, 128, 128)},
                {"thistle", Color(216, 191, 216)},
                {"tomato", Color(255, 99, 71)},
                {"turquoise", Color(64, 224, 208)},
                {"violet", Color(238, 130, 238)},
                {"wheat", Color(245, 222, 179)},
                {"whitesmoke", Color(245, 245, 245)},
                {"yellowgreen", Color(154, 205, 50)},
                {"transparent", Color(0, 0, 0, 0)}
        };

        auto it = namedColors.find(lower);
        if (it != namedColors.end()) {
            return it->second;
        }

        // Hex colors: #RGB, #RRGGBB, #RRGGBBAA
        if (colorStr[0] == '#') {
            std::string hex = colorStr.substr(1);

            // Remove any whitespace
            hex.erase(std::remove_if(hex.begin(), hex.end(), ::isspace), hex.end());

            if (hex.length() == 3) {
                // Expand shorthand: #RGB -> #RRGGBB
                hex = std::string(1, hex[0]) + hex[0] +
                      std::string(1, hex[1]) + hex[1] +
                      std::string(1, hex[2]) + hex[2];
            }

            if (hex.length() == 6) {
                try {
                    int r = std::stoi(hex.substr(0, 2), nullptr, 16);
                    int g = std::stoi(hex.substr(2, 2), nullptr, 16);
                    int b = std::stoi(hex.substr(4, 2), nullptr, 16);
                    return Color(r, g, b);
                } catch (...) {
                    return Colors::Black;
                }
            } else if (hex.length() == 8) {
                // #RRGGBBAA format
                try {
                    int r = std::stoi(hex.substr(0, 2), nullptr, 16);
                    int g = std::stoi(hex.substr(2, 2), nullptr, 16);
                    int b = std::stoi(hex.substr(4, 2), nullptr, 16);
                    int a = std::stoi(hex.substr(6, 2), nullptr, 16);
                    return Color(r, g, b, a);
                } catch (...) {
                    return Colors::Black;
                }
            }
        }

        // RGB/RGBA functions: rgb(255, 128, 0) or rgba(255, 128, 0, 0.5)
        if (lower.substr(0, 4) == "rgb(" || lower.substr(0, 5) == "rgba(") {
            size_t start = lower.find('(');
            size_t end = lower.find(')', start);
            if (start != std::string::npos && end != std::string::npos) {
                std::string params = lower.substr(start + 1, end - start - 1);

                // Replace commas and percentages
                std::replace(params.begin(), params.end(), ',', ' ');
                std::replace(params.begin(), params.end(), '%', ' ');

                std::istringstream iss(params);
                float r, g, b, a = 1.0f;

                // Try to read values
                if (iss >> r >> g >> b) {
                    // Check if alpha value exists
                    iss >> a;

                    // Handle percentage values (if values > 1 and <= 100, assume direct RGB)
                    if (r <= 1.0f && g <= 1.0f && b <= 1.0f &&
                        (r > 0 || g > 0 || b > 0)) {
                        // Normalized values (0-1)
                        r *= 255;
                        g *= 255;
                        b *= 255;
                    }

                    // Clamp values
                    r = std::max(0.0f, std::min(255.0f, r));
                    g = std::max(0.0f, std::min(255.0f, g));
                    b = std::max(0.0f, std::min(255.0f, b));
                    a = std::max(0.0f, std::min(1.0f, a));

                    return Color(
                            static_cast<int>(r),
                            static_cast<int>(g),
                            static_cast<int>(b),
                            static_cast<int>(a * 255)
                    );
                }
            }
        }

        // HSL function: hsl(180, 50%, 50%)
        if (lower.substr(0, 4) == "hsl(" || lower.substr(0, 5) == "hsla(") {
            size_t start = lower.find('(');
            size_t end = lower.find(')', start);
            if (start != std::string::npos && end != std::string::npos) {
                std::string params = lower.substr(start + 1, end - start - 1);

                // Replace commas and percentages
                std::replace(params.begin(), params.end(), ',', ' ');
                std::replace(params.begin(), params.end(), '%', ' ');

                std::istringstream iss(params);
                float h, s, l, a = 1.0f;

                if (iss >> h >> s >> l) {
                    iss >> a;  // Try to read alpha

                    // Convert percentage to 0-1
                    s = s / 100.0f;
                    l = l / 100.0f;

                    // HSL to RGB conversion
                    h = std::fmod(h, 360.0f);
                    if (h < 0) h += 360.0f;
                    h = h / 360.0f;

                    float r, g, b;
                    if (s == 0) {
                        r = g = b = l;  // Gray
                    } else {
                        auto hue2rgb = [](float p, float q, float t) {
                            if (t < 0) t += 1;
                            if (t > 1) t -= 1;
                            if (t < 1.0f/6.0f) return p + (q - p) * 6 * t;
                            if (t < 1.0f/2.0f) return q;
                            if (t < 2.0f/3.0f) return p + (q - p) * (2.0f/3.0f - t) * 6;
                            return p;
                        };

                        float q = l < 0.5f ? l * (1 + s) : l + s - l * s;
                        float p = 2 * l - q;
                        r = hue2rgb(p, q, h + 1.0f/3.0f);
                        g = hue2rgb(p, q, h);
                        b = hue2rgb(p, q, h - 1.0f/3.0f);
                    }

                    return Color(
                            static_cast<int>(r * 255),
                            static_cast<int>(g * 255),
                            static_cast<int>(b * 255),
                            static_cast<int>(a * 255)
                    );
                }
            }
        }

        // Default fallback
        return Colors::Black;
    }

    std::string GetFileExtension(const std::string& filePath) {
        size_t dotPos = filePath.find_last_of('.');
        if (dotPos == std::string::npos) return "";

        std::string ext = filePath.substr(dotPos + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        return ext;
    }

    std::string LoadFile(const std::string& filePath) {
        if (filePath.empty()) return "";

        std::ifstream file(PathFromUtf8(filePath));
        if (!file.is_open()) {
            debugOutput << "Failed to open file: " << filePath << std::endl;
            return "// Error: Could not load file: " + filePath;
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        file.close();

        return buffer.str();
    }

    std::string FormatFileSize(size_t bytes) {
        std::ostringstream oss;
        if (bytes >= 1024 * 1024 * 1024) {
            oss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0 * 1024.0)) << " GB";
        } else if (bytes >= 1024 * 1024) {
            oss << std::fixed << std::setprecision(2) << (bytes / (1024.0 * 1024.0)) << " MB";
        } else if (bytes >= 1024) {
            oss << std::fixed << std::setprecision(2) << (bytes / 1024.0) << " KB";
        } else {
            oss << bytes << " bytes";
        }
        return oss.str();
    }

    std::string GetExecutableDir() {
        std::string path;
#if defined(__ANDROID__)
        // Before the __linux__ arm (bionic defines both): /proc/self/exe names
        // the zygote (app_process), not the app. The android_main glue exports
        // the app-private files dir as HOME; use it as the anchor directory.
        const char* home = std::getenv("HOME");
        return (home && *home) ? std::string(home) : std::string(".");
#elif defined(__linux__) || defined(__unix__)
        char buf[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
        if (len > 0) {
            buf[len] = '\0';
            path = buf;
        }
#elif defined(_WIN32) || defined(_WIN64)
        // Must use the wide API: GetModuleFileNameA converts through the
        // legacy ANSI code page, turning any character it can't represent
        // (e.g. Thai folder names) into literal '?', which then poisons every
        // asset path derived from the executable directory.
        wchar_t buf[4096];
        DWORD len = GetModuleFileNameW(nullptr, buf,
                                       DWORD(sizeof(buf) / sizeof(buf[0]) - 1));
        if (len > 0 && len < sizeof(buf) / sizeof(buf[0]) - 1) {
            path = WideToUtf8(std::wstring(buf, len));
        }
#elif defined(__APPLE__)
        char buf[PATH_MAX];
        uint32_t size = sizeof(buf);
        if (_NSGetExecutablePath(buf, &size) == 0) {
            char resolved[PATH_MAX];
            if (realpath(buf, resolved)) {
                path = resolved;
            } else {
                path = buf;
            }
        }
#endif
        debugOutput << "GetExecutableDir exec=" << path << std::endl;
        if (!path.empty()) {
            auto pos = path.find_last_of("/\\");
            if (pos != std::string::npos) {
                return path.substr(0, pos);
            }
        }
        return ".";
    }

    bool RunsInMacAppSandbox() {
#if defined(__APPLE__) && !defined(ULTRACANVAS_IOS)
        // macOS gives every sandboxed program its container's name.
        static const bool sandboxed = std::getenv("APP_SANDBOX_CONTAINER_ID") != nullptr;
        return sandboxed;
#else
        return false;
#endif
    }

    void OpenURL(const std::string& url) {
        // An address is often someone else's text - a link in a message. One
        // that starts with '-' would be taken for an option by the program
        // that opens it, and one with a control character is no address.
        if (url.empty() || url[0] == '-' ||
            std::any_of(url.begin(), url.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; })) {
            debugOutput << "UltraCanvas: OpenURL refused an address that is not one" << std::endl;
            return;
        }
#if defined(_WIN32) || defined(_WIN64)
        ShellExecuteW(nullptr, L"open", Utf8ToWide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(ULTRACANVAS_IOS)
        // system() does not exist on iOS: UIApplication opens it
        // (OS/iOS/UltraCanvasiOSApplication.mm).
        OpenURLiOS(url);
#elif defined(__ANDROID__)
        // No processes to start in an app's sandbox: an ACTION_VIEW intent,
        // through the activity (OS/Android/UltraCanvasAndroidApplication.cpp).
        OpenURLAndroid(url);
#elif defined(__EMSCRIPTEN__)
        // No processes in the browser sandbox (system() fails with ENOSYS);
        // a new tab is the browser's "open URL". Popup blockers may refuse it
        // outside a user gesture, which is when apps call this anyway.
        EM_ASM({ window.open(UTF8ToString($0), '_blank', 'noopener'); }, url.c_str());
#else
        // The address as the opener's own argument, never through a shell:
        // system("xdg-open \"" + url + "\"") ran whatever a "$(...)" or a
        // quote in the address said.
#if defined(__APPLE__)
        // A program from the Mac App Store starts no other program: the
        // system's NSWorkspace opens the address for it.
        if (RunsInMacAppSandbox()) {
            OpenURLMacOS(url);
            return;
        }
        const char* opener = "open";
#else
        const char* opener = "xdg-open";
#endif
        std::string error;
        if (!LaunchDetachedProcess({opener, url}, "", error)) {
            debugOutput << "UltraCanvas: OpenURL could not start " << opener << ": " << error << std::endl;
        }
#endif
    }

    bool OpenAppSettings() {
#if defined(ULTRACANVAS_IOS)
        return OpenAppSettingsiOS();
#elif defined(__ANDROID__)
        return OpenAppSettingsAndroid();
#else
        return false;
#endif
    }

#if defined(_WIN32) || defined(_WIN64)
    namespace {
    // A child's environment block (CREATE_UNICODE_ENVIRONMENT): the parent's,
    // with the extras replacing any variable of the same name - compared
    // without regard to case, as Windows names them.
    std::wstring ChildEnvironmentBlock(const std::vector<std::pair<std::string, std::string>>& extraEnvironment) {
        std::wstring environmentBlock;
        std::vector<std::wstring> entries;
        if (LPWCH parentEnv = GetEnvironmentStringsW()) {
            for (LPWCH scan = parentEnv; *scan; ) {
                std::wstring entry(scan);
                scan += entry.size() + 1;
                const size_t eq = entry.find(L'=');
                // A leading '=' marks Windows' per-drive current
                // directories ("=C:=C:\\dir"); they are kept verbatim.
                bool replaced = false;
                if (eq != std::wstring::npos && eq != 0) {
                    const std::wstring name = entry.substr(0, eq);
                    for (const auto& extra : extraEnvironment) {
                        if (_wcsicmp(name.c_str(), Utf8ToWide(extra.first).c_str()) == 0) {
                            replaced = true;
                            break;
                        }
                    }
                }
                if (!replaced) entries.push_back(entry);
            }
            FreeEnvironmentStringsW(parentEnv);
        }
        for (const auto& extra : extraEnvironment) {
            entries.push_back(Utf8ToWide(extra.first) + L'=' + Utf8ToWide(extra.second));
        }
        for (const std::wstring& entry : entries) {
            environmentBlock += entry;
            environmentBlock.push_back(L'\0');
        }
        environmentBlock.push_back(L'\0');
        return environmentBlock;
    }
    }  // namespace
#endif

    namespace {
        // `given` and the monitor the program is started from, which its first
        // window opens on (UltraCanvasLaunchScreen.h).
        std::vector<std::pair<std::string, std::string>> WithLaunchScreen(
                std::vector<std::pair<std::string, std::string>> given) {
            for (auto& variable : LaunchScreenEnvironment()) given.push_back(std::move(variable));
            return given;
        }
    }  // namespace

    bool LaunchDetachedProcess(const std::vector<std::string>& argv,
                               const std::string& workingDirectory,
                               std::string& outError) {
        return LaunchDetachedProcess(argv, workingDirectory, {}, outError);
    }

    bool LaunchDetachedProcess(const std::vector<std::string>& argv,
                               const std::string& workingDirectory,
                               const std::vector<std::pair<std::string, std::string>>& givenEnvironment,
                               std::string& outError) {
        outError.clear();
        const auto extraEnvironment = WithLaunchScreen(givenEnvironment);
        if (argv.empty() || argv[0].empty()) {
            outError = "No application to launch.";
            return false;
        }
#if defined(_WIN32) || defined(_WIN64)
        // Standard argv quoting: quote arguments containing spaces / tabs /
        // quotes, backslash-escape embedded quotes (and the backslashes
        // directly before them).
        std::wstring cmdLine;
        for (const std::string& a : argv) {
            if (!cmdLine.empty()) cmdLine += L' ';
            const std::wstring w = Utf8ToWide(a);
            if (!w.empty() && w.find_first_of(L" \t\"") == std::wstring::npos) {
                cmdLine += w;
                continue;
            }
            cmdLine += L'"';
            size_t backslashes = 0;
            for (wchar_t c : w) {
                if (c == L'\\') { ++backslashes; continue; }
                if (c == L'"') cmdLine.append(backslashes * 2 + 1, L'\\');
                else cmdLine.append(backslashes, L'\\');
                backslashes = 0;
                cmdLine += c;
            }
            cmdLine.append(backslashes * 2, L'\\');
            cmdLine += L'"';
        }
        const std::wstring dirW = Utf8ToWide(workingDirectory);
        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
        mutableCmd.push_back(L'\0');
        // The inherited environment as it is (nullptr), or a block with the
        // extras in it.
        std::wstring environmentBlock;
        if (!extraEnvironment.empty()) environmentBlock = ChildEnvironmentBlock(extraEnvironment);
        if (!CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE,
                            CREATE_NEW_PROCESS_GROUP | DETACHED_PROCESS | CREATE_UNICODE_ENVIRONMENT,
                            environmentBlock.empty() ? nullptr : environmentBlock.data(),
                            dirW.empty() ? nullptr : dirW.c_str(),
                            &si, &pi)) {
            outError = "Could not start \"" + argv[0] + "\".";
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
#else
        const pid_t pid = ::fork();
        if (pid < 0) {
            outError = std::string("Could not start \"") + argv[0] + "\": " +
                       std::strerror(errno);
            return false;
        }
        if (pid == 0) {
            // Grandchild execs in its own session; the intermediate child
            // exits immediately so the parent can reap it and the launched
            // program is never our zombie.
            if (::fork() == 0) {
                ::setsid();
                if (!workingDirectory.empty()) {
                    if (::chdir(workingDirectory.c_str()) != 0) {
                        // Keep the inherited directory - starting the program
                        // in the wrong folder still beats not starting it.
                    }
                }
                for (const auto& extra : extraEnvironment)
                    ::setenv(extra.first.c_str(), extra.second.c_str(), 1);
                std::vector<char*> args;
                args.reserve(argv.size() + 1);
                for (const std::string& a : argv)
                    args.push_back(const_cast<char*>(a.c_str()));
                args.push_back(nullptr);
                ::execvp(args[0], args.data());
                ::_exit(127);
            }
            ::_exit(0);
        }
        int status = 0;
        ::waitpid(pid, &status, 0);
        return true;
#endif
    }

    // ========================================================================
    // STARTING A PROGRAM AS ADMINISTRATOR, OR THROUGH THE SHELL
    // ========================================================================

    namespace {

#if !defined(_WIN32) && !defined(_WIN64)
    // `name` on PATH, "" when it is not there.
    std::string ProgramOnPath(const std::string& name) {
        const char* path = std::getenv("PATH");
        if (!path) return {};
        std::stringstream folders(path);
        std::string folder;
        while (std::getline(folders, folder, ':')) {
            if (folder.empty()) continue;
            const std::string candidate = folder + "/" + name;
            if (::access(candidate.c_str(), X_OK) == 0) return candidate;
        }
        return {};
    }
#endif

    }  // namespace

    bool CanLaunchElevated() {
#if defined(_WIN32) || defined(_WIN64)
        return true;
#elif defined(__APPLE__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        return false;
#else
        return !ProgramOnPath("pkexec").empty();
#endif
    }

    bool ShellLaunchProcess(const std::string& file,
                            const std::vector<std::string>& arguments,
                            const std::string& workingDirectory,
                            const std::vector<std::pair<std::string, std::string>>& givenEnvironment,
                            bool asAdministrator,
                            std::string& outError) {
        outError.clear();
        const auto extraEnvironment = WithLaunchScreen(givenEnvironment);
        if (file.empty()) {
            outError = "No application to launch.";
            return false;
        }
#if defined(_WIN32) || defined(_WIN64)
        // The arguments as one command line, quoted as LaunchDetachedProcess
        // quotes them.
        std::wstring parameters;
        for (const std::string& a : arguments) {
            if (!parameters.empty()) parameters += L' ';
            const std::wstring w = Utf8ToWide(a);
            if (!w.empty() && w.find_first_of(L" \t\"") == std::wstring::npos) {
                parameters += w;
                continue;
            }
            parameters += L'"';
            size_t backslashes = 0;
            for (wchar_t c : w) {
                if (c == L'\\') { ++backslashes; continue; }
                if (c == L'"') parameters.append(backslashes * 2 + 1, L'\\');
                else parameters.append(backslashes, L'\\');
                backslashes = 0;
                parameters += c;
            }
            parameters.append(backslashes * 2, L'\\');
            parameters += L'"';
        }
        // The variables for the moment of the call: the shell starts the
        // program with this process's environment. The old values come back
        // after it.
        std::vector<std::pair<std::wstring, std::wstring>> before;
        std::vector<bool> had;
        for (const auto& extra : extraEnvironment) {
            const std::wstring name = Utf8ToWide(extra.first);
            wchar_t buffer[32767];
            const DWORD length = GetEnvironmentVariableW(name.c_str(), buffer, 32767);
            had.push_back(length > 0);
            before.emplace_back(name, length > 0 ? std::wstring(buffer, length) : std::wstring());
            SetEnvironmentVariableW(name.c_str(), Utf8ToWide(extra.second).c_str());
        }
        const std::wstring fileW = Utf8ToWide(file);
        const std::wstring dirW = Utf8ToWide(workingDirectory);
        SHELLEXECUTEINFOW info = {};
        info.cbSize = sizeof(info);
        info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
        info.lpVerb = asAdministrator ? L"runas" : nullptr;
        info.lpFile = fileW.c_str();
        info.lpParameters = parameters.empty() ? nullptr : parameters.c_str();
        info.lpDirectory = dirW.empty() ? nullptr : dirW.c_str();
        info.nShow = SW_SHOWNORMAL;
        // For a program that is not ours: the monitor the system puts its
        // window on when it asks for no place itself.
        LaunchScreen screen;
        if (CurrentLaunchScreen(screen)) {
            info.fMask |= SEE_MASK_HMONITOR;
            info.hMonitor = MonitorFromPoint(POINT{screen.x + screen.width / 2, screen.y + screen.height / 2},
                                             MONITOR_DEFAULTTONEAREST);
        }
        const BOOL started = ShellExecuteExW(&info);
        const DWORD failure = started ? 0 : GetLastError();
        for (size_t i = 0; i < before.size(); ++i) {
            SetEnvironmentVariableW(before[i].first.c_str(), had[i] ? before[i].second.c_str() : nullptr);
        }
        if (!started) {
            outError = failure == ERROR_CANCELLED
                    ? "Starting \"" + file + "\" as administrator was cancelled."
                    : "Could not start \"" + file + "\" (error " + std::to_string(failure) + ").";
            return false;
        }
        return true;
#else
        std::vector<std::string> argv;
        if (asAdministrator) {
#if defined(__APPLE__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__)
            outError = "Starting a program as administrator is not available here.";
            return false;
#else
            const std::string pkexec = ProgramOnPath("pkexec");
            if (pkexec.empty()) {
                outError = "Starting \"" + file + "\" as administrator needs pkexec (polkit), which is not installed.";
                return false;
            }
            // pkexec clears the environment and starts in the root's home:
            // env puts the display back, the variables asked for and the
            // folder (env -C).
            argv = {pkexec, "env"};
            if (!workingDirectory.empty()) {
                argv.push_back("-C");
                argv.push_back(workingDirectory);
            }
            for (const char* name : {"DISPLAY", "XAUTHORITY", "WAYLAND_DISPLAY", "XDG_RUNTIME_DIR", "LANG"}) {
                if (const char* value = std::getenv(name)) argv.push_back(std::string(name) + "=" + value);
            }
            for (const auto& extra : extraEnvironment) argv.push_back(extra.first + "=" + extra.second);
            argv.push_back(file);
            argv.insert(argv.end(), arguments.begin(), arguments.end());
            return LaunchDetachedProcess(argv, "", outError);
#endif
        }
        argv.push_back(file);
        argv.insert(argv.end(), arguments.begin(), arguments.end());
        return LaunchDetachedProcess(argv, workingDirectory, extraEnvironment, outError);
#endif
    }

    // ========================================================================
    // RUNNING A CHILD PROCESS AND KEEPING WHAT IT SAYS
    // ========================================================================

    namespace {

#if !defined(_WIN32) && !defined(_WIN64)

    // Blocks SIGPIPE for this thread only, and drains one if it arrives.
    //
    // Writing to a pipe whose reader has exited raises SIGPIPE, whose default
    // action is to kill the process - so a filter that exits early on a bad
    // page would take the whole application down with it. Blocking it turns
    // that into an ordinary EPIPE from write().
    //
    // Per-thread rather than process-wide: signal(SIGPIPE, SIG_IGN) would
    // change behaviour for every other thread and outlive this call, which a
    // library has no business doing to its host.
    class SigPipeBlocker {
    public:
        SigPipeBlocker() {
            sigset_t blocked;
            sigemptyset(&blocked);
            sigaddset(&blocked, SIGPIPE);
            active = pthread_sigmask(SIG_BLOCK, &blocked, &previous) == 0;
            // Already blocked by the caller: leave their disposition alone,
            // and do not drain a signal that may be theirs.
            wasBlockedBefore = active && sigismember(&previous, SIGPIPE) == 1;
        }

        // Called when a write reports EPIPE, which is the only way this code
        // provokes a SIGPIPE.
        void NotePipeClosed() { provoked = true; }

        ~SigPipeBlocker() {
            if (!active) return;

            // Drain only a SIGPIPE we know we caused, so it is not delivered
            // the moment the mask is restored.
            //
            // Gated on having actually seen EPIPE, rather than on asking
            // sigpending() what is waiting, and the difference matters in a
            // threaded program. A SIGPIPE raised by write() is directed at
            // the calling thread, so if we saw EPIPE the signal is pending
            // for *this* thread and nothing else can take it - sigwait
            // returns immediately. Deciding from sigpending() would also
            // match a process-directed SIGPIPE meant for somebody else, and
            // if that one were consumed elsewhere between the question and
            // the answer, sigwait would block forever.
            //
            // sigwait rather than sigtimedwait because macOS does not
            // implement sigtimedwait at all.
            if (provoked && !wasBlockedBefore) {
                sigset_t waitFor;
                sigemptyset(&waitFor);
                sigaddset(&waitFor, SIGPIPE);
                int signo = 0;
                (void)sigwait(&waitFor, &signo);
            }
            pthread_sigmask(SIG_SETMASK, &previous, nullptr);
        }

        SigPipeBlocker(const SigPipeBlocker&) = delete;
        SigPipeBlocker& operator=(const SigPipeBlocker&) = delete;

    private:
        sigset_t previous{};
        bool active = false;
        bool wasBlockedBefore = false;
        bool provoked = false;
    };

    void CloseIfOpen(int& fd) {
        if (fd >= 0) { ::close(fd); fd = -1; }
    }

#endif

    }  // namespace

    ProcessOutput RunProcessCaptured(
            const std::vector<std::string>& argv,
            const std::vector<unsigned char>& input,
            const std::vector<std::pair<std::string, std::string>>& extraEnvironment,
            const ProcessOutputCallback& onOutput) {

        ProcessOutput result;
        if (argv.empty() || argv[0].empty()) {
            result.error = "No program to run.";
            return result;
        }

#if defined(_WIN32) || defined(_WIN64)
        SECURITY_ATTRIBUTES inheritable = {};
        inheritable.nLength = sizeof(inheritable);
        inheritable.bInheritHandle = TRUE;

        HANDLE inRead = nullptr, inWrite = nullptr;
        HANDLE outRead = nullptr, outWrite = nullptr;
        HANDLE errRead = nullptr, errWrite = nullptr;

        auto closeAll = [&]() {
            for (HANDLE* h : {&inRead, &inWrite, &outRead, &outWrite, &errRead, &errWrite}) {
                if (*h) { CloseHandle(*h); *h = nullptr; }
            }
        };

        if (!CreatePipe(&inRead, &inWrite, &inheritable, 0) ||
            !CreatePipe(&outRead, &outWrite, &inheritable, 0) ||
            !CreatePipe(&errRead, &errWrite, &inheritable, 0)) {
            closeAll();
            result.error = "Could not create pipes for \"" + argv[0] + "\".";
            return result;
        }

        // Our ends must not reach the child, or the child holds a writer open
        // and our reads never see end-of-file.
        SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

        // Same quoting rule as LaunchDetachedProcess: CreateProcessW takes one
        // command line, so the list has to be re-joined - but by us, to the
        // documented rule, rather than by a shell with its own ideas.
        std::wstring cmdLine;
        for (const std::string& a : argv) {
            if (!cmdLine.empty()) cmdLine += L' ';
            const std::wstring w = Utf8ToWide(a);
            if (!w.empty() && w.find_first_of(L" \t\"") == std::wstring::npos) {
                cmdLine += w;
                continue;
            }
            cmdLine += L'"';
            size_t backslashes = 0;
            for (wchar_t c : w) {
                if (c == L'\\') { ++backslashes; continue; }
                if (c == L'"') cmdLine.append(backslashes * 2 + 1, L'\\');
                else cmdLine.append(backslashes, L'\\');
                backslashes = 0;
                cmdLine += c;
            }
            cmdLine.append(backslashes * 2, L'\\');
            cmdLine += L'"';
        }

        // A child environment block: the parent's, with the extras replacing
        // any variable of the same name.
        std::wstring environmentBlock = ChildEnvironmentBlock(extraEnvironment);

        STARTUPINFOW si = {};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = inRead;
        si.hStdOutput = outWrite;
        si.hStdError = errWrite;

        PROCESS_INFORMATION pi = {};
        std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
        mutableCmd.push_back(L'\0');

        const BOOL launched = CreateProcessW(
                nullptr, mutableCmd.data(), nullptr, nullptr, TRUE,
                CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                environmentBlock.data(), nullptr, &si, &pi);

        // The child owns its ends now; holding ours open would keep the
        // pipes from ever reporting end-of-file.
        CloseHandle(inRead);  inRead = nullptr;
        CloseHandle(outWrite); outWrite = nullptr;
        CloseHandle(errWrite); errWrite = nullptr;

        if (!launched) {
            closeAll();
            result.error = "Could not start \"" + argv[0] + "\".";
            return result;
        }
        result.started = true;

        // Read on threads while this one writes: a filter that emits as it
        // consumes would otherwise fill its output pipe and stop reading,
        // and both sides would wait for the other forever.
        std::vector<unsigned char> capturedOut;
        std::string capturedErr;
        // The two readers take turns at onOutput: its contract is one call at a time.
        std::mutex callbackMutex;
        auto report = [&](const char* data, size_t size, bool fromError) {
            if (!onOutput) return;
            std::lock_guard<std::mutex> lock(callbackMutex);
            onOutput(data, size, fromError);
        };
        std::thread outReader([&]() {
            char buffer[64 * 1024];
            DWORD got = 0;
            while (ReadFile(outRead, buffer, sizeof(buffer), &got, nullptr) && got > 0) {
                capturedOut.insert(capturedOut.end(), buffer, buffer + got);
                report(buffer, got, false);
            }
        });
        std::thread errReader([&]() {
            char buffer[8 * 1024];
            DWORD got = 0;
            while (ReadFile(errRead, buffer, sizeof(buffer), &got, nullptr) && got > 0) {
                capturedErr.append(buffer, got);
                report(buffer, got, true);
            }
        });

        size_t written = 0;
        while (written < input.size()) {
            DWORD wrote = 0;
            const DWORD chunk = static_cast<DWORD>(
                    std::min<size_t>(64 * 1024, input.size() - written));
            if (!WriteFile(inWrite, input.data() + written, chunk, &wrote, nullptr) || wrote == 0)
                break;   // the child stopped reading; its exit code explains why
            written += wrote;
        }
        CloseHandle(inWrite); inWrite = nullptr;

        outReader.join();
        errReader.join();
        WaitForSingleObject(pi.hProcess, INFINITE);

        DWORD code = 0;
        GetExitCodeProcess(pi.hProcess, &code);
        result.exitCode = static_cast<int>(code);
        result.standardOutput = std::move(capturedOut);
        result.standardError = std::move(capturedErr);

        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        closeAll();
        return result;
#else
        int inPipe[2] = {-1, -1}, outPipe[2] = {-1, -1}, errPipe[2] = {-1, -1};
        // The child writes errno here when the program cannot be run; a
        // program that runs closes it. An exit code of 127 alone says
        // nothing: a shell uses it, and pkexec for a wrong password.
        int startPipe[2] = {-1, -1};
        if (::pipe(inPipe) != 0) {
            result.error = std::string("Could not create a pipe: ") + std::strerror(errno);
            return result;
        }
        if (::pipe(outPipe) != 0 || ::pipe(errPipe) != 0 || ::pipe(startPipe) != 0) {
            for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1]})
                if (fd >= 0) ::close(fd);
            result.error = std::string("Could not create a pipe: ") + std::strerror(errno);
            return result;
        }

        ::fcntl(startPipe[1], F_SETFD, FD_CLOEXEC);

        const pid_t pid = ::fork();
        if (pid < 0) {
            for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1],
                           startPipe[0], startPipe[1]})
                ::close(fd);
            result.error = std::string("Could not start \"") + argv[0] + "\": " +
                           std::strerror(errno);
            return result;
        }

        if (pid == 0) {
            // Child. Only async-signal-safe work from here to execvp: the
            // strings below were all built before the fork.
            ::dup2(inPipe[0], STDIN_FILENO);
            ::dup2(outPipe[1], STDOUT_FILENO);
            ::dup2(errPipe[1], STDERR_FILENO);
            for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1], startPipe[0]})
                ::close(fd);

            for (const auto& extra : extraEnvironment)
                ::setenv(extra.first.c_str(), extra.second.c_str(), 1);

            std::vector<char*> args;
            args.reserve(argv.size() + 1);
            for (const std::string& a : argv)
                args.push_back(const_cast<char*>(a.c_str()));
            args.push_back(nullptr);

            // execvp, not system() or popen(): the arguments go to the
            // program as they are, and no shell is between us and it.
            ::execvp(args[0], args.data());
            const int reason = errno;
            [[maybe_unused]] const ssize_t told = ::write(startPipe[1], &reason, sizeof(reason));
            ::_exit(127);   // conventional "command not found"
        }

        CloseIfOpen(inPipe[0]);
        CloseIfOpen(outPipe[1]);
        CloseIfOpen(errPipe[1]);
        CloseIfOpen(startPipe[1]);

        // Non-blocking, and this is load-bearing rather than tidiness.
        //
        // poll() reporting POLLOUT means one byte of pipe buffer is free, not
        // 64K. A *blocking* write of a full buffer then parks inside the
        // kernel until the child has consumed all of it - and if the child is
        // meanwhile blocked writing its own output, because we are not
        // draining it while we sit in that write, neither side can move.
        // Both processes end up in anon_pipe_write and the job never
        // finishes. Non-blocking turns that into a short count and lets the
        // loop go round to read.
        for (int fd : {inPipe[1], outPipe[0], errPipe[0], startPipe[0]}) {
            if (fd >= 0) {
                const int flags = ::fcntl(fd, F_GETFL, 0);
                if (flags >= 0) ::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            }
        }

        SigPipeBlocker noSigPipe;

        size_t written = 0;
        if (input.empty()) CloseIfOpen(inPipe[1]);

        char buffer[64 * 1024];
        while (inPipe[1] >= 0 || outPipe[0] >= 0 || errPipe[0] >= 0) {
            pollfd fds[3];
            int count = 0;
            const int inIndex  = inPipe[1]  >= 0 ? count++ : -1;
            if (inIndex  >= 0) fds[inIndex]  = {inPipe[1],  POLLOUT, 0};
            const int outIndex = outPipe[0] >= 0 ? count++ : -1;
            if (outIndex >= 0) fds[outIndex] = {outPipe[0], POLLIN, 0};
            const int errIndex = errPipe[0] >= 0 ? count++ : -1;
            if (errIndex >= 0) fds[errIndex] = {errPipe[0], POLLIN, 0};

            const int ready = ::poll(fds, static_cast<nfds_t>(count), -1);
            if (ready < 0) {
                if (errno == EINTR) continue;
                break;
            }

            if (inIndex >= 0 && (fds[inIndex].revents & (POLLOUT | POLLERR | POLLHUP))) {
                if (fds[inIndex].revents & (POLLERR | POLLHUP)) {
                    CloseIfOpen(inPipe[1]);   // the child stopped reading
                } else {
                    const size_t remaining = input.size() - written;
                    const ssize_t wrote = ::write(inPipe[1], input.data() + written,
                                                  std::min<size_t>(remaining, sizeof(buffer)));
                    if (wrote > 0) {
                        written += static_cast<size_t>(wrote);
                        if (written == input.size()) CloseIfOpen(inPipe[1]);
                    } else if (wrote < 0 && errno != EINTR && errno != EAGAIN) {
                        if (errno == EPIPE) noSigPipe.NotePipeClosed();
                        CloseIfOpen(inPipe[1]);
                    }
                }
            }

            if (outIndex >= 0 && (fds[outIndex].revents & (POLLIN | POLLERR | POLLHUP))) {
                const ssize_t got = ::read(outPipe[0], buffer, sizeof(buffer));
                if (got > 0) {
                    result.standardOutput.insert(result.standardOutput.end(),
                                                 buffer, buffer + got);
                    if (onOutput) onOutput(buffer, static_cast<size_t>(got), false);
                } else if (got == 0 || (errno != EINTR && errno != EAGAIN)) {
                    CloseIfOpen(outPipe[0]);
                }
            }

            if (errIndex >= 0 && (fds[errIndex].revents & (POLLIN | POLLERR | POLLHUP))) {
                const ssize_t got = ::read(errPipe[0], buffer, sizeof(buffer));
                if (got > 0) {
                    result.standardError.append(buffer, static_cast<size_t>(got));
                    if (onOutput) onOutput(buffer, static_cast<size_t>(got), true);
                } else if (got == 0 || (errno != EINTR && errno != EAGAIN)) {
                    CloseIfOpen(errPipe[0]);
                }
            }
        }

        CloseIfOpen(inPipe[1]);
        CloseIfOpen(outPipe[0]);
        CloseIfOpen(errPipe[0]);

        int status = 0;
        while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }

        int reason = 0;
        const bool notRun = ::read(startPipe[0], &reason, sizeof(reason)) == static_cast<ssize_t>(sizeof(reason));
        CloseIfOpen(startPipe[0]);

        result.started = true;
        if (WIFEXITED(status)) {
            result.exitCode = WEXITSTATUS(status);
            if (notRun) {
                result.started = false;
                result.error = "\"" + argv[0] + "\" could not be run (not found, "
                               "or not executable).";
            }
        } else if (WIFSIGNALED(status)) {
            result.exitCode = -1;
            result.error = "\"" + argv[0] + "\" was killed by signal " +
                           std::to_string(WTERMSIG(status)) + ".";
        }
        return result;
#endif
    }

    std::string NormalizePath(const std::string& in) {
#if defined(_WIN32) || defined(_WIN64)
        constexpr char kSeparator = '\\';
        std::string result = in;
        std::replace(result.begin(), result.end(), '/', '\\');
#else
        constexpr char kSeparator = '/';
        // A path that does not exist stays as it was given: realpath leaves
        // its buffer undefined then (glibc cuts it at the first missing part).
        char real[PATH_MAX];
        std::string result = realpath(in.c_str(), real) ? std::string(real) : in;
#endif
        // A folder given with a separator at its end keeps exactly one, so a
        // file name appends to it as it is. '\' is a separator only on
        // Windows: elsewhere it is a character of a name, and "a\" is a file
        // whose name ends in it, not a folder ("a\/" would reach nothing).
#if defined(_WIN32) || defined(_WIN64)
        const bool endsInSeparator = !in.empty() && (in.back() == '/' || in.back() == '\\');
#else
        const bool endsInSeparator = !in.empty() && in.back() == '/';
#endif
        if (endsInSeparator && (result.empty() || result.back() != kSeparator)) {
            result.push_back(kSeparator);
        }
        return result;
    }

    bool IsHiddenFileSystemEntry(const std::filesystem::path& path) {
        const std::string name = PathToUtf8(path.filename());
        if (!name.empty() && name.front() == '.') return true;
#if defined(_WIN32) || defined(_WIN64)
        const DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_HIDDEN))
            return true;
#elif defined(UF_HIDDEN)
        // macOS (and the BSDs): the Finder-hidden flag, e.g. on ~/Library.
        struct stat sb{};
        if (::stat(path.c_str(), &sb) == 0 && (sb.st_flags & UF_HIDDEN))
            return true;
#endif
        return false;
    }

    std::vector<UserFolderInfo> GetWellKnownUserFolders() {
        std::vector<UserFolderInfo> folders;
        // Keeps only existing directories, each once (two configured entries
        // may point at the same folder).
        auto add = [&folders](UserFolderKind kind, const std::filesystem::path& p) {
            std::error_code ec;
            if (p.empty() || !std::filesystem::is_directory(p, ec) || ec) return;
            const std::string path = PathToUtf8(p);
            for (const UserFolderInfo& f : folders)
                if (f.path == path) return;
            std::string label = PathToUtf8(p.filename());
            if (label.empty()) label = path;
            folders.push_back({kind, path, label});
        };

#if defined(_WIN32) || defined(_WIN64)
        static const std::pair<const KNOWNFOLDERID*, UserFolderKind> kKnown[] = {
            {&FOLDERID_Desktop,   UserFolderKind::Desktop},
            {&FOLDERID_Documents, UserFolderKind::Documents},
            {&FOLDERID_Downloads, UserFolderKind::Downloads},
            {&FOLDERID_Music,     UserFolderKind::Music},
            {&FOLDERID_Pictures,  UserFolderKind::Pictures},
            {&FOLDERID_Videos,    UserFolderKind::Videos},
        };
        for (const auto& [id, kind] : kKnown) {
            PWSTR wpath = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(*id, 0, nullptr, &wpath)) && wpath)
                add(kind, std::filesystem::path(wpath));   // path-string-ok: wide
            if (wpath) CoTaskMemFree(wpath);
        }
#else
        const char* homeEnv = std::getenv("HOME");
        const std::string home = homeEnv ? std::string(homeEnv) : std::string();
        if (home.empty()) return folders;
#if defined(__APPLE__)
        add(UserFolderKind::Desktop,   home + "/Desktop");
        add(UserFolderKind::Documents, home + "/Documents");
        add(UserFolderKind::Downloads, home + "/Downloads");
        add(UserFolderKind::Music,     home + "/Music");
        add(UserFolderKind::Pictures,  home + "/Pictures");
        add(UserFolderKind::Videos,    home + "/Movies");
        add(UserFolderKind::Public,    home + "/Public");
#else
        // xdg-user-dirs: ~/.config/user-dirs.dirs holds lines like
        //   XDG_DOWNLOAD_DIR="$HOME/Downloads"
        // with the names localized at account creation ("$HOME/Schreibtisch").
        // Only a leading $HOME is substituted and only absolute results count,
        // both per the spec; a missing file falls back to the English names.
        std::unordered_map<std::string, std::string> configured;
        const char* xdgConfig = std::getenv("XDG_CONFIG_HOME");
        const std::string configDir = (xdgConfig && *xdgConfig)
                ? std::string(xdgConfig) : home + "/.config";
        std::ifstream in(UltraCanvas::PathFromUtf8(configDir + "/user-dirs.dirs"));
        std::string line;
        while (std::getline(in, line)) {
            line = Trim(line);
            if (line.empty() || line.front() == '#') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string value = line.substr(eq + 1);
            if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
                value = value.substr(1, value.size() - 2);
            if (value.rfind("$HOME/", 0) == 0) value = home + value.substr(5);
            else if (value == "$HOME") value = home;
            if (value.empty() || value.front() != '/') continue;
            configured[line.substr(0, eq)] = value;
        }
        struct XdgEntry { const char* key; UserFolderKind kind; const char* fallback; };
        static const XdgEntry kXdg[] = {
            {"XDG_DESKTOP_DIR",     UserFolderKind::Desktop,   "Desktop"},
            {"XDG_DOCUMENTS_DIR",   UserFolderKind::Documents, "Documents"},
            {"XDG_DOWNLOAD_DIR",    UserFolderKind::Downloads, "Downloads"},
            {"XDG_MUSIC_DIR",       UserFolderKind::Music,     "Music"},
            {"XDG_PICTURES_DIR",    UserFolderKind::Pictures,  "Pictures"},
            {"XDG_VIDEOS_DIR",      UserFolderKind::Videos,    "Videos"},
            {"XDG_PUBLICSHARE_DIR", UserFolderKind::Public,    "Public"},
            {"XDG_TEMPLATES_DIR",   UserFolderKind::Templates, "Templates"},
        };
        // Compare with any trailing separator stripped, so a value like
        // "$HOME/" (which normalizes to ".../home/" and keeps the slash) still
        // matches the home folder.
        auto stripTrailing = [](std::string s) {
            while (s.size() > 1 && (s.back() == '/' || s.back() == '\\'))
                s.pop_back();
            return s;
        };
        const std::string homeKey =
                stripTrailing(PathToUtf8(PathFromUtf8(home).lexically_normal()));
        for (const XdgEntry& x : kXdg) {
            const auto it = configured.find(x.key);
            const std::filesystem::path p = (it != configured.end())
                    ? PathFromUtf8(it->second)
                    : PathFromUtf8(home) / x.fallback;
            // An entry set to the home folder itself means "disabled".
            if (stripTrailing(PathToUtf8(p.lexically_normal())) == homeKey) continue;
            add(x.kind, p);
        }
#endif
#endif
        return folders;
    }
}

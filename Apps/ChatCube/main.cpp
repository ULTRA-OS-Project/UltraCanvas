// Apps/ChatCube/main.cpp
// ChatCube - the ULTRA OS native messenger. Chat directly between two
// computers (end-to-end encrypted, peer to peer when both are online), in
// groups through a relay server. The identity is a key made on this
// computer - behind a password and/or an authenticator code (UltraAuthenticator)
// when its owner chooses, with an e-mail and a phone number to recover it. Built on UltraIM, whose
// provider modules carry the networks - ChatCube Direct, Matrix and
// Telegram; XMPP and others follow as further providers.
//
//   ChatCube                     open the window
//   ChatCube --dark              in the dark look (else the one the Settings window chose)
//   ChatCube --debug             and say what the networks do, on stderr
//   ChatCube --log <file>        the same, appended to a file
//   ChatCube --minimized         start in the background, the window minimized
//   ChatCube --relay <url>       use that relay from now on (as Settings > Networks > Relay)
//                                (what UltraDesktop's "start with the desktop" asks)
//   ChatCube --version / --help
//
// On Android the same code is libChatCube.so: main() becomes
// ultracanvas_app_main(), which the framework's android_main() calls once
// the sandbox, the unpacked assets and the first surface exist; the
// providers are linked in and registered here rather than loaded as modules
// (linked/ChatCubeLinkedProviders.h), and there is no second copy to hand
// off to - the activity is one. Packaging: Apps/ChatCube/android/README.md.
// On iOS and iPadOS likewise: ChatCube.app, whose main() is the framework's
// (OS/iOS/UltraCanvasiOSMain.mm) and calls ultracanvas_app_main() once UIKit
// has launched; the providers linked in, one copy kept by the system.
// Packaging: Apps/ChatCube/ios/README.md.
//
// Version: 0.2.8 - the scrollbars the person chose (TakeHostShape)
// Version: 0.2.7 - the storage large files go through (ChatCubeCloud.h), before the networks start
// Version: 0.2.6 - macOS: the provider modules in the bundle's Contents/PlugIns/UltraIM (package-macos.sh)
// Version: 0.2.5 - --relay <url>: the relay to use, kept as the Settings window keeps it
// Version: 0.2.4 - iOS / iPadOS: ultracanvas_app_main, the providers linked in, no single-instance lock
// Version: 0.2.3 - Android: ultracanvas_app_main, the providers linked in, no single-instance lock
// Version: 0.2.2 - provider modules on demand: ChatCube Direct and the networks in use at start
// Version: 0.2.1 - the look decided again at every change (the desktop's, the Settings window's): the
//                  provider asks ChatCube::DarkLook; the elements follow the theme by default
// Version: 0.2.0 - the theme under the Own policy: ThemeFor over the settings' look (System follows the desktop) and --dark, the host's fonts
// Version: 0.1.5 - the settings (ChatCubeSettings): the look from them unless --dark says, handed to the window
// Version: 0.1.4 - --minimized (UltraDesktop's "start with the desktop")
// Version: 0.1.4 - a video's preview picture from the video backend (UltraCanvasVideoThumbnail) when
//                  VideoFX is not built in or cannot read the clip
// Version: 0.1.3 - the preview pictures of files sent (UltraIM_SetPreviewMaker): pictures through the
//                  image pipeline, videos through VideoFX when it is built in
// Version: 0.1.2 - --dark
// Version: 0.1.1 - --debug and --log
// Version: 0.1.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework / ULTRA OS

#include "ui/ChatCubeCloud.h"
#include "ui/ChatCubeSettings.h"
#include "ui/ChatCubeTheme.h"
#include "ui/ChatCubeWindow.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasDataFolder.h"
#include "UltraCanvasDebug.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasNotificationActivation.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasSingleInstance.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasVideoThumbnail.h"
#include "UltraIM/UltraIMCore.h"
#include "UltraLocalisation/UltraLocalisation.h"
#include "UltraNet/UltraNetCore.h"
#include "UltraNet/UltraNetPlugins.h"
#include "UltraRTC/UltraRTCCore.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#if defined(CHATCUBE_HAS_VIDEOFX)
#include "VideoFX/VideoFX.h"
#endif

// Android and iOS keep one copy of an app themselves, and start it through
// the framework's own entry point (ultracanvas_app_main below).
#if defined(__ANDROID__) || defined(ULTRACANVAS_IOS)
#define CHATCUBE_MOBILE 1
#endif

// The providers linked into the app instead of loaded as modules: CMake
// defines CHATCUBE_LINKED_PROVIDERS where it links them (always on Android
// and iOS, -DCHATCUBE_LINK_PROVIDERS=ON elsewhere).
#if defined(CHATCUBE_LINKED_PROVIDERS)
#include "ChatCubeLinkedProviders.h"
#endif

// CHATCUBE_VERSION comes from the build alone: CMake reads the first line of
// Docs/ChatCube/CHANGELOG.md (cmake/UltraCanvasVersion.cmake). No fallback.
#ifndef CHATCUBE_VERSION
#error "CHATCUBE_VERSION is not defined: build through CMake, which reads it from Docs/ChatCube/CHANGELOG.md"
#endif

namespace {

namespace fs = std::filesystem;

#if !defined(CHATCUBE_LINKED_PROVIDERS)
bool HasModule(const fs::path& dir) {
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string ext = UltraCanvas::PathToUtf8(it->path().extension());
        if (ext == ".so" || ext == ".dll" || ext == ".dylib") return true;
    }
    return false;
}

// Where the provider modules are: $CHATCUBE_PLUGIN_DIR, else - in a macOS
// bundle - Contents/PlugIns/UltraIM, else Plugins/UltraIM next to the
// program or up to two folders above it (the build tree keeps executables
// and plug-ins side by side under build/).
std::string ResolvePluginDirectory() {
    const std::string fromEnv = UltraCanvas::GetEnvUtf8("CHATCUBE_PLUGIN_DIR");
    if (!fromEnv.empty()) return fromEnv;
    fs::path base = UltraCanvas::PathFromUtf8(UltraCanvas::GetExecutableDir());
#if defined(__APPLE__)
    // Contents/MacOS/ChatCube: the bundle's plug-ins folder, spelt as macOS
    // spells it - a case-sensitive volume has no Contents/Plugins.
    const fs::path inBundle = base.parent_path() / "PlugIns" / "UltraIM";
    if (HasModule(inBundle)) return UltraCanvas::PathToUtf8(inBundle);
#endif
    for (int up = 0; up < 3; ++up) {
        const fs::path candidate = base / "Plugins" / "UltraIM";
        if (HasModule(candidate)) return UltraCanvas::PathToUtf8(candidate);
        if (!base.has_parent_path() || base.parent_path() == base) break;
        base = base.parent_path();
    }
    return "Plugins/UltraIM";
}
#endif

// A JPEG no larger than `maxSide` on its longer side, from the file at
// `path`: a picture through the image pipeline (which reads every format
// this build does and resizes as it writes), a video's first second through
// VideoFX, drawn into a pixmap and handed to the same writer.
bool WriteJpegPreview(const std::string& from, const std::string& out, int maxSide, int& w, int& h) {
    UltraCanvas::UCImagePtr image = UltraCanvas::UCImage::GetFresh(from);
    if (!image || !image->IsValid()) return false;
    UltraCanvas::UCImageSave::ImageExportOptions options;
    options.format = UltraCanvas::UCImageSaveFormat::JPEG;
    // A preview is small and passing (72); a picture a network asks for at
    // full size - Telegram's photo, 2560 a side - is the one people keep.
    options.jpeg.quality = maxSide > 640 ? 88 : 72;
    options.preserveTransparency = false;
    options.preserveMetadata = false;
    options.maintainAspectRatio = true;
    // Never larger than the picture itself.
    const int side = std::max(1, std::min(maxSide, std::max(image->GetWidth(), image->GetHeight())));
    options.targetWidth = side;
    options.targetHeight = side;
    if (!image->Save(out, options).empty()) return false;
    UltraCanvas::UCImagePtr written = UltraCanvas::UCImage::GetFresh(out);
    if (!written || !written->IsValid()) return false;
    w = written->GetWidth();
    h = written->GetHeight();
    return true;
}

// A video's frame through the video backend (UltraCanvasVideoThumbnail: a
// GStreamer / Media Foundation / AVFoundation grab, a short way into the clip
// past a black start), written as PNG, then as the JPEG.
bool VideoBackendPreview(const std::string& path, const std::string& out, int maxSide, int& w, int& h) {
    UltraCanvas::VideoThumbnailRequest request;
    request.maxWidth = maxSide;
    request.maxHeight = maxSide;
    const std::string png = out + ".png";
    if (!UltraCanvas::SaveVideoThumbnail(path, png, request)) return false;
    const bool ok = WriteJpegPreview(png, out, maxSide, w, h);
    std::error_code ec;
    fs::remove(UltraCanvas::PathFromUtf8(png), ec);
    return ok;
}

bool MakePreview(const std::string& path, const std::string& mimeType, int maxSide, const std::string& out,
                 int& w, int& h) {
    if (mimeType.rfind("video/", 0) != 0) return WriteJpegPreview(path, out, maxSide, w, h);
#if defined(CHATCUBE_HAS_VIDEOFX)
    // The frame a second in (the first is often black), already scaled.
    VideoFX::VideoFXFrame frame;
    bool grabbed = VideoFX::VideoFX_ExtractFrame(path, 1.0, frame, maxSide, maxSide) == VideoFX::VideoFXResult::Ok &&
                   frame.IsValid();
    if (!grabbed)
        grabbed = VideoFX::VideoFX_ExtractFrame(path, 0.0, frame, maxSide, maxSide) == VideoFX::VideoFXResult::Ok &&
                  frame.IsValid();
    if (grabbed) {
        // Into a pixmap (premultiplied ARGB; a frame is opaque), then out as
        // a QOI file the image pipeline reads, then as the JPEG.
        UltraCanvas::UCPixmap pixmap;
        if (pixmap.Init(frame.width, frame.height) && pixmap.GetPixelData()) {
            uint32_t* pixels = pixmap.GetPixelData();
            for (int y = 0; y < frame.height; ++y) {
                for (int x = 0; x < frame.width; ++x) {
                    const uint8_t* p = &frame.pixels[(static_cast<size_t>(y) * frame.width + x) * 4];
                    pixels[static_cast<size_t>(y) * frame.width + x] =
                        (0xFFu << 24) | (static_cast<uint32_t>(p[0]) << 16) | (static_cast<uint32_t>(p[1]) << 8) | p[2];
                }
            }
            pixmap.MarkDirty();
            const std::string qoi = out + ".qoi";
            if (UltraCanvas::SavePixmapAsQoiFile(pixmap, qoi).empty()) {
                const bool ok = WriteJpegPreview(qoi, out, maxSide, w, h);
                std::error_code ec;
                fs::remove(UltraCanvas::PathFromUtf8(qoi), ec);
                if (ok) return true;
            }
        }
    }
#endif
    // Without VideoFX, or a clip it cannot read: the video backend's own grab.
    return VideoBackendPreview(path, out, maxSide, w, h);
}

void PrintUsage(const char* program) {
    std::printf("ChatCube %s - the ULTRA OS messenger\n\n"
                "Usage: %s [--dark] [--minimized] [--relay <url>] [--debug | --log <file>]\n"
                "       [--version | --help]\n\n"
                "  --dark                the dark look (otherwise the one chosen in Settings)\n"
                "  --minimized           start with the window minimized: messages arrive in\n"
                "                        the background (a desktop starting it with itself)\n"
                "  --relay <url>         use this relay from now on, as Settings > Networks >\n"
                "                        Relay would (a test's own relay, a private one)\n"
                "  --debug               say what the networks do (sign-ins, TDLib's answers,\n"
                "                        the relay) on stderr; Telegram's own log goes to\n"
                "                        telegram/tdlib.log in the data folder either way\n"
                "  --log <file>          the same, appended to <file>\n\n"
                "Environment:\n"
                "  CHATCUBE_PLUGIN_DIR   where the UltraIM provider modules are\n"
                "  ULTRACANVAS_DEBUG_LOG 1, or a file: what --debug / --log set\n"
                "  ULTRAIM_TDJSON_PATH   a libtdjson to use instead of the one in Plugins/UltraIM/tdlib\n",
                CHATCUBE_VERSION, program);
}

} // namespace

#if defined(CHATCUBE_MOBILE)
// Android: a shared library loaded by the activity, not a program (as the
// demo's). iOS: the framework's main() calls this once UIKit has launched.
extern "C" int ultracanvas_app_main(int argc, char** argv) {
#else
int main(int argc, char** argv) {
#endif
    bool dark = false;
    bool minimized = false;
    std::string relay;
    for (int i = 1; i < argc; ++i) {
        // Windows starts ChatCube with it for a click on one of its toasts
        // (ChatCubeAlerts: RegisterNotificationActivator) - not an option.
        if (UltraCanvas::IsNotificationActivationArgument(argv[i])) continue;
        if (std::strcmp(argv[i], "--version") == 0) {
            std::printf("ChatCube %s\n", CHATCUBE_VERSION);
            return EXIT_SUCCESS;
        }
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            PrintUsage(argv[0]);
            return EXIT_SUCCESS;
        }
        if (std::strcmp(argv[i], "--dark") == 0) {
            dark = true;
            continue;
        }
        if (std::strcmp(argv[i], "--minimized") == 0) {
            minimized = true;
            continue;
        }
        if (std::strcmp(argv[i], "--relay") == 0) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "ChatCube: --relay needs a relay's address\n");
                return EXIT_FAILURE;
            }
            relay = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--debug") == 0) {
            UltraCanvas::SetDebugOutputEnabled(true);
            continue;
        }
        if (std::strcmp(argv[i], "--log") == 0) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "ChatCube: --log needs a file\n");
                return EXIT_FAILURE;
            }
            UltraCanvas::SetDebugOutputFile(argv[++i]);     // enables the stream too
            continue;
        }
        std::fprintf(stderr, "ChatCube: unknown option %s\n\n", argv[i]);
        PrintUsage(argv[0]);
        return EXIT_FAILURE;
    }

#if !defined(CHATCUBE_MOBILE)
    // One ChatCube per user: two would share, and fight over, one identity.
    // (On Android the activity is the one copy, and on iOS the app is; a
    // second launch raises it.)
    using UltraCanvas::UltraCanvasSingleInstance;
    UltraCanvasSingleInstance instance("org.ultraos.chatcube", "ChatCube");
    const UltraCanvasSingleInstance::Start start = instance.Claim();
    if (start == UltraCanvasSingleInstance::Start::HandedOff) return EXIT_SUCCESS;
#endif

    UltraCanvas::UltraCanvasApplication app;
    if (!app.Initialize("ChatCube")) {
        std::fprintf(stderr, "ChatCube: the UltraCanvas application could not be initialised (no display?)\n");
        return EXIT_FAILURE;
    }
#if !defined(CHATCUBE_MOBILE)
    if (start == UltraCanvasSingleInstance::Start::AlreadyRunning)
        return UltraCanvasSingleInstance::RunAlreadyRunningAlert(app, "ChatCube");
#endif
    // What the Settings window chose last - the desktop's look under
    // System - and --dark over it.
    ChatCube::Settings settings;
    settings.Load();
    // --relay: kept as the Settings window keeps it, before the window signs
    // in. (The emulator test points the phone at a relay on its host.)
    if (!relay.empty() && relay != settings.relayServer) {
        settings.relayServer = relay;
        settings.Save();
    }
    ChatCube::SetLookChoice(settings.look);
    if (dark) ChatCube::ForceDarkLook();
    app.SetDefaultWindowIcon(UltraCanvas::NormalizePath(UltraCanvas::GetResourcesDir() + "media/appicon/ChatCube.png"));
    // The look, before any element is built: every element and the lists'
    // own painting take their colours from it (ui/ChatCubeTheme.h). The
    // app's own theme under the policy, built again on every change of the
    // desktop (light or dark under System, its fonts) and when the Settings
    // window changes the look; the window styles itself again then
    // (ChatCubeWindow::ApplyLook). The framework's elements ChatCube does not
    // colour itself - menus, dialogs, the tree's and lists' scroll bars -
    // follow the theme as they would under the host's.
    app.SetThemePolicy(UltraCanvas::ThemePolicy::Own);
    UltraCanvas::UltraCanvasUIElement::SetFollowThemeByDefault(true);
    app.SetThemeProvider([](const UltraCanvas::HostAppearance& host) {
        UltraCanvas::UltraCanvasTheme theme = ChatCube::ThemeFor(ChatCube::DarkLook(host.dark));
        theme.TakeHostFonts(host);
        theme.TakeHostShape(host);
        return theme;
    });

    UltraNet_Initialize();
    UltraRtc_Initialize();

    UltraIMConfig config;
    config.appId = "org.ultraos.chatcube";
#if !defined(CHATCUBE_LINKED_PROVIDERS)
    config.pluginDirectory = ResolvePluginDirectory();
    // UltraNet's plug-ins (mDNS for the local network) sit next to UltraIM's.
    const fs::path netPlugins = UltraCanvas::PathFromUtf8(config.pluginDirectory).parent_path() / "UltraNet";
    std::error_code netError;
    if (fs::is_directory(netPlugins, netError)) UltraNet_SetPluginDirectory(UltraCanvas::PathToUtf8(netPlugins));
#endif
    // (Linked in, on Android and iOS: no module folder - the providers are
    // registered below.)
    const fs::path data = UltraCanvas::UltraCanvasDataFolder("ChatCube");
    config.dataDirectory = UltraCanvas::PathToUtf8(data);
    config.cacheDirectory = UltraCanvas::PathToUtf8(data / "cache");
    // Files larger than the relay takes go through the owner's ULTRA OS Cloud:
    // there before the networks, so that what the last run did not finish
    // goes on.
    const auto cloud = std::make_shared<ChatCube::CloudStorage>(
        UltraCanvas::PathToUtf8(data / "cloud"),
        [&app](std::function<void()> task) { app.PostToUIThread(std::move(task)); });
    cloud->SetChoices({settings.cloudFiles, settings.cloudDeleteAfterDays});
    UltraIM_SetFileStore(cloud);
    UltraIM_Initialize(config);
#if defined(CHATCUBE_LINKED_PROVIDERS)
    // The providers linked into the app, before anything asks for one:
    // UltraIM_LoadProvider below then finds them registered.
    ChatCube::RegisterLinkedProviders();
#endif
    // The preview picture a provider sends along with a picture or a video.
    UltraIM_SetPreviewMaker(MakePreview);
    // Every UltraIM event and callback reaches the window on the UI thread.
    UltraIM_SetEventDispatcher([&app](std::function<void()> task) { app.PostToUIThread(std::move(task)); });
    // The modules on demand: ChatCube Direct, and the networks in use (those
    // signed in to - UltraIM keeps them in ultraim-providers.txt in the data
    // folder); another network's module is loaded when its button is pressed.
    UltraIM_LoadProvider("direct");
    UltraIM_LoadUsedProviders();

    int exitCode = EXIT_SUCCESS;
    {
        ChatCube::ChatCubeWindow window(CHATCUBE_VERSION, "direct", settings, cloud);
        if (!window.Create()) {
            std::fprintf(stderr, "%s\n", UltraCanvas::Tr("ChatCube: the window could not be created.").c_str());
            exitCode = EXIT_FAILURE;
        } else {
            window.onClosed = [&app]() { app.Exit(); };
            window.Show();
            if (minimized) {
                // Once the window manager has it: a window not yet mapped
                // cannot be iconified.
                app.StartTimer(400, false, [&window](UltraCanvas::TimerId) { window.Minimize(); });
            }
#if !defined(CHATCUBE_MOBILE)
            instance.ListenRaise();
#endif
            app.Run();
#if !defined(CHATCUBE_MOBILE)
            instance.Close();
#endif
        }
        // Providers stop (and their callbacks with them) before the window goes.
        UltraIM_Shutdown();
    }
    UltraIM_SetFileStore(nullptr);
    cloud->Close();
    UltraRtc_Shutdown();
    UltraNet_Shutdown();
    return exitCode;
}

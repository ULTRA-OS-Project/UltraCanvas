# cmake/UltraCanvasPlatformFeatures.cmake
# Which platform backends the library compiles: the ULTRACANVAS_HAS_NATIVE_*,
# ULTRACANVAS_HAS_PORTABLE_DEVICES and ULTRACANVAS_HAS_NETWORK_PLACES switches.
#
# Each core file (UltraCanvasFolderWatcher.cpp, UltraCanvasTrash.cpp, ...)
# compiles a fallback unless its switch is set, so every scope that compiles or
# tests one of them must agree on the answer. The top-level CMakeLists.txt
# includes this module above every add_subdirectory, so the library and Tests/
# (sibling scopes) inherit the same values. UltraCanvas/CMakeLists.txt includes
# it as well, so an application that adds the library directory on its own
# (add_subdirectory(.../UltraCanvas/UltraCanvas)) gets the same backends instead
# of every fallback; the guard makes that second include a no-op under the
# top-level build.
#
# Adding a platform means dropping its backend under OS/<Platform>/ and adding
# it to the condition below.
include_guard(GLOBAL)

# Native folder watching (UltraCanvasFolderWatcher: inotify /
# ReadDirectoryChangesW / FSEvents). The core file compiles a null-returning
# fallback unless this is set, so a disagreement between the library and
# Tests/ is either a duplicate symbol or a missing one at link time.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_FOLDER_WATCH ON)
endif()

# Which platforms can answer "is this file in use by another program"
# (UltraCanvasFileLock: Windows share-mode probe + Restart Manager, Linux
# /proc). The core file compiles a null-returning fallback unless this is
# set, and the library and Tests/ must agree about which side defines it.
if(WIN32 OR (UNIX AND NOT APPLE AND NOT ANDROID AND NOT EMSCRIPTEN))
    set(ULTRACANVAS_HAS_NATIVE_FILE_LOCK ON)
endif()

# Which platforms can reach phones, cameras and players that are not a drive
# (UltraCanvasPortableDevices: Windows Portable Devices - MTP / PTP; on macOS
# Image Capture - an iPhone's photos and a camera's card, read-only). Same
# reason as above: the core file compiles a null-returning fallback unless this
# is set. Linux desktops mount such devices themselves (gvfs).
if(WIN32 OR (APPLE AND NOT IOS))
    set(ULTRACANVAS_HAS_PORTABLE_DEVICES ON)
endif()

# Which platforms can list the network's computers and shares and the WSL
# distributions (UltraCanvasNetworkPlaces: WNetOpenEnum, NetShareEnum, the Lxss
# registry key). Windows only; elsewhere the core file compiles empty lists.
if(WIN32)
    set(ULTRACANVAS_HAS_NETWORK_PLACES ON)
endif()

# Which platforms can hold a single-instance lock (UltraCanvasInstanceLock:
# flock() on Linux, the BSDs and macOS, LockFileEx on Windows). Same reason as
# above: the core file compiles an "Unsupported" fallback unless this is set,
# and the library and Tests/ must agree about which side defines the backend.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_INSTANCE_LOCK ON)
endif()

# Which platforms have a trash UltraCanvasTrash can move files into: the
# Recycle Bin (Windows), the Finder's Trash (macOS) and the freedesktop.org
# trash (Linux, the BSDs). Android and WebAssembly have none; there the core
# file compiles a fallback that always fails, and TrashAvailable() is false.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_TRASH ON)
endif()

# Same decision, same reasons, for the volume monitor (UltraCanvasVolumeMonitor:
# WM_DEVICECHANGE / poll() on /proc/self/mountinfo / NSWorkspace mount
# notifications). macOS is included here where it is absent above, because a
# workspace notification needs no API the folder watcher was missing. Without
# the define the core file compiles a null-returning fallback and the monitor
# polls the volume list instead - correct, just slower to notice.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_VOLUME_MONITOR ON)
endif()

# And for the session lock (UltraCanvasSessionLock: WTS session notifications /
# logind and the screensaver over D-Bus / the loginwindow's distributed
# notifications). Without the define the core file compiles a backend that
# never starts: nothing is reported, and a listener keeps its own idle timeout.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_SESSION_LOCK ON)
endif()

# And for starting a program at sign-in (UltraCanvasLaunchAtLogin: an XDG
# autostart entry / the HKCU Run key / a LaunchAgent). Without the define the
# core file compiles a fallback: LaunchAtLoginAvailable() is false.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_LAUNCH_AT_LOGIN ON)
endif()

# And for installing a font for the user (UltraCanvasUserFonts: the
# XDG fonts folder and its fontconfig cache / the per-user Windows fonts
# folder and its HKCU value / ~/Library/Fonts). Without the define the core
# file compiles a fallback: UserFontInstallAvailable() is false.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_USER_FONTS ON)
endif()

# Which platforms can give a copy its original's dates (UltraCanvasFileTimes:
# SetFileTime on Windows, setattrlist + utimensat on macOS, utimensat on Linux
# and the BSDs). Elsewhere the core file copies the modification date through
# std::filesystem.
if(NOT IOS AND (WIN32 OR APPLE OR (UNIX AND NOT ANDROID AND NOT EMSCRIPTEN)))
    set(ULTRACANVAS_HAS_NATIVE_FILE_TIMES ON)
endif()

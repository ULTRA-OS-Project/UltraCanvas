// include/UltraCanvasUserFonts.h
// Installing a font for the person signed in - what a font manager's
// "Install" does - and taking it away again. No administrator is asked: the
// font goes into the user's own font folder, where every program the user
// starts afterwards finds it, and is also made available in this program
// straight away (RegisterFontFile, UltraCanvasApplication.h).
//
//   UserFontInstallOptions options;
//   options.fileName = "PlayfairDisplay-Regular.ttf";   // the download was named by its hash
//   UserFontInstallResult installed;
//   std::string error;
//   if (!InstallUserFontFile(downloadedPath, options, installed, error)) ShowError(error);
//   ...
//   if (!UninstallUserFontFile(installed.installedPath, error)) ShowError(error);
//
// Only a font file is installed: FreeType must read it (ReadFontFileInfo,
// UltraCanvasFontFile.h) and it must be one every platform's font system
// takes - TrueType or OpenType, a single font (.ttf, .otf) or a collection
// (.ttc, .otc). A web font (WOFF, WOFF2), a Type 1 or a bitmap font is
// refused, so a font installed here is a font everywhere.
//
// Only a file in the user's font folder is uninstalled, never a system font
// nor a file somewhere else, whatever path is handed in. A font that is in
// use stays usable in the programs that have it open - in this one too,
// since a running text stack cannot drop one file's faces (RegisterFontFile
// has no unregister) - until they are restarted.
//
// Backends:
//   Linux, BSD  $XDG_DATA_HOME/fonts (~/.local/share/fonts), the folder
//               fontconfig's standard configuration reads for the user; the
//               folder's fontconfig cache is rebuilt, so a program started
//               next finds the font without a scan of its own. Not available
//               in a Flatpak or a Snap, whose data folder is their own.
//   Windows     %LOCALAPPDATA%\Microsoft\Windows\Fonts with a value under
//               HKCU\Software\Microsoft\Windows NT\CurrentVersion\Fonts - the
//               per-user install Windows 10 1809 introduced and Explorer's
//               "Install" does - plus AddFontResourceEx and a WM_FONTCHANGE
//               broadcast, so running programs that listen see it at once.
//               Not available before Windows 10 1809, nor in an MSIX package,
//               whose writes to HKCU and %LOCALAPPDATA% stay inside the
//               package.
//   macOS       ~/Library/Fonts, which the system's font service watches.
//               Not available in an App Sandbox.
// Android, iOS and WebAssembly have no fonts a user installs:
// UserFontInstallAvailable() is false there and the calls fail.
//
// Call from the UI thread: making the font available in this program
// changes the text stack's global state, as RegisterFontFile does.
//
// Version: 1.0.0 - install, uninstall and list the user's own fonts
// Last Modified: 2026-12-05
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasFontFile.h"   // FontFileInfo

#include <string>
#include <vector>

namespace UltraCanvas {

    // How a font file is installed.
    struct UserFontInstallOptions {
        // The file's name in the user's font folder
        // ("PlayfairDisplay-Regular.ttf"), without a folder. Empty: the
        // source file's own name. The extension must be .ttf, .otf, .ttc or
        // .otc.
        std::string fileName;
        // A different file of that name already installed is replaced;
        // false refuses to. The same bytes already there are never an
        // error: the install then only makes sure the font is active.
        bool replaceExisting = false;
        // Make the font available in this program too (RegisterFontFile),
        // where an application is running. False leaves it to the programs
        // started from now on.
        bool makeAvailableHere = true;
    };

    // What an install did.
    struct UserFontInstallResult {
        // Where the font is now (UTF-8): the path UninstallUserFontFile takes.
        std::string installedPath;
        // The families the file brings, each once, from its name records
        // ("Playfair Display").
        std::vector<std::string> families;
        // The same file was installed already; nothing was copied.
        bool alreadyInstalled = false;
        // An older, different file of that name was replaced.
        bool replaced = false;
    };

    // Whether this platform - and this kind of install - can install fonts
    // for the user. A particular file can still fail (a full disk);
    // InstallUserFontFile answers for that one.
    bool UserFontInstallAvailable();

    // The folder fonts are installed into for this user (UTF-8), whether or
    // not it exists yet; empty where UserFontInstallAvailable() is false.
    std::string GetUserFontDirectory();

    // Copies `sourcePath` into the user's font folder and tells the system,
    // so programs find it. False with a short, user-readable reason in
    // `error` when it could not be done; nothing is left half installed (a
    // file the system refused is deleted again).
    bool InstallUserFontFile(const std::string& sourcePath, const UserFontInstallOptions& options,
                             UserFontInstallResult& result, std::string& error);

    // Takes a font installed with InstallUserFontFile (or by hand, into the
    // same folder) away: the system is told and the file is deleted. False
    // with a reason in `error` when the path is not in the user's font
    // folder or the file cannot be deleted (Windows: a program holds it
    // open); the font is then still installed.
    bool UninstallUserFontFile(const std::string& installedPath, std::string& error);

    // Whether `path` names a font file in the user's font folder - one
    // UninstallUserFontFile would take away.
    bool IsUserFontFile(const std::string& path);

    // Every font file in the user's font folder (UTF-8 paths, sorted),
    // including subfolders, which fontconfig reads on Linux; empty where
    // UserFontInstallAvailable() is false.
    std::vector<std::string> GetUserFontFiles();

    // ===== BACKEND INTERFACE (implemented per platform under OS/<Platform>/) =====
    // Not part of the public surface: callers use the functions above, which
    // check the file and copy it. Platforms without a backend get the
    // fallback in core/UltraCanvasUserFonts.cpp; CMake sets
    // ULTRACANVAS_HAS_NATIVE_USER_FONTS where one exists.
    namespace UserFontBackend {
        bool Available();
        // The user's font folder; empty when there is none.
        std::string Directory();
        // The file is in place: tell the system (a registry value, a font
        // cache). Undone by Deactivate.
        bool Activate(const std::string& installedPath, const FontFileInfo& info, std::string& error);
        // The file is about to be deleted: withdraw what Activate did.
        bool Deactivate(const std::string& installedPath, std::string& error);
        // The file is gone: let the system notice (a font cache rebuilt).
        void AfterRemoval(const std::string& installedPath);
    }

} // namespace UltraCanvas

// include/UltraCanvasDesktopEntry.h
// Freedesktop desktop entries (".desktop") — what a Linux/BSD shortcut is.
//
// A desktop entry is the Linux counterpart of a Windows ".lnk"
// (UltraCanvasShellLink.h): a small text file that names a program to start,
// a document or URL to open, the command line to use, and the icon it should
// be drawn with. This module reads one, resolves its icon name through the
// icon themes installed on the machine, and expands its Exec line into an
// argument vector.
//
// It is the framework's single reader for the format: the "Open with"
// service builds its application index from it, and the filer widget draws
// and launches the entries a folder holds. Reading is plain text plus
// std::filesystem, so it is safe on background threads and costs no
// dependency; nothing here launches anything (see UltraCanvasFileAssociations
// for that).
// Author: UltraCanvas Framework
#pragma once

#include <string>
#include <vector>

namespace UltraCanvas {

    // ===== WHAT A DESKTOP ENTRY SAYS =====
    struct UCDesktopEntry {
        // Type=. An entry of an unknown type is still readable — it simply
        // has nothing to start.
        enum class Kind { Unknown, Application, Link, Directory };

        Kind kind = Kind::Unknown;
        std::string name;             // Name=, in the user's language
        std::string genericName;      // GenericName=, e.g. "Web Browser"
        std::string comment;          // Comment=, the tooltip text
        std::string exec;             // Exec=, its quotes and field codes intact
        std::string tryExec;          // TryExec=
        std::string workingDirectory; // Path=
        std::string iconName;         // Icon=, an icon name or an absolute path
        std::string url;              // URL=, for Kind::Link
        std::vector<std::string> mimeTypes;   // MimeType=
        std::vector<std::string> categories;  // Categories=, e.g. Graphics, RasterGraphics
        std::string startupWMClass;   // StartupWMClass=, the WM_CLASS its windows carry
        bool terminal = false;        // Terminal=true — needs a terminal window
        bool noDisplay = false;       // NoDisplay=true — not for menus
        bool hidden = false;          // Hidden=true — "deleted", ignore it

        // Resolved against this machine, empty when it is not there:
        std::string iconFile;         // the image file `iconName` resolves to
        std::string program;          // the executable Exec/TryExec runs

        // Not from a desktop entry at all: the Windows shortcut (".lnk") an
        // application listing on Windows read this entry from. Launching
        // opens the shortcut the way Explorer does, which also starts the
        // ones that name no plain program (an installer's advertised
        // shortcut). Empty for a desktop entry.
        std::string shortcutPath;
        // Not from a desktop entry either: the AppUserModelID of a Microsoft
        // Store application on Windows ("Microsoft.WindowsCalculator_8wekyb3d8bbwe!App"),
        // which has no program file of its own to start and no shortcut on
        // disk. Launching activates the application by it. Empty otherwise.
        std::string appUserModelId;
        // The file the entry was read from (ReadDesktopEntry sets it): where
        // a launcher's Properties say the application is defined. Empty for
        // an entry made in memory.
        std::string entryFile;
    };

    // Extension test only, no file access.
    bool IsDesktopEntryPath(const std::string& path);

    // Read `path`'s [Desktop Entry] group. False when the file cannot be read
    // or carries no such group — a file that merely ends in ".desktop" is
    // therefore never mistaken for one. Localized keys are resolved against
    // the user's language (LC_MESSAGES / LC_ALL / LANG), falling back to the
    // unlocalized value.
    bool ReadDesktopEntry(const std::string& path, UCDesktopEntry& out);

    // The image file an Icon= value names: an absolute path as it stands, or
    // an icon name looked up in the installed icon themes — the configured
    // theme and what it inherits, then hicolor (which every theme falls back
    // to), then the flat pixmaps directories. `desiredSize` picks between the
    // sizes a theme installs: the exact size if it has it, else a scalable
    // (SVG) icon, else the nearest larger one. "" when nothing matches.
    // Answers are cached; the cache is dropped by RefreshDesktopIconThemes().
    std::string FindDesktopIconFile(const std::string& iconName, int desiredSize);

    // The icon theme in use. Detected once from the desktop's own settings
    // (GTK's settings.ini, KDE's kdeglobals), and overridable by a host that
    // tracks the setting itself — pass "" to go back to detection.
    void SetDesktopIconTheme(const std::string& themeName);
    std::string GetDesktopIconTheme();
    // Forget the detected theme, its inheritance chain and every cached
    // lookup — after the user changes theme, or a package installs icons.
    void RefreshDesktopIconThemes();

    // Exec= expanded into an argument vector, ready for exec(): the field
    // codes %f/%F/%u/%U are replaced by `files` (%i/%c/%k and unknown codes
    // are dropped, "%%" is a literal percent), and an entry with no file code
    // gets them appended. Empty when the entry has no command.
    // All of `files` go into the one command, also in place of %f and %u:
    // whether the program takes more than one a start is
    // DesktopEntryTakesFiles' to say.
    std::vector<std::string> DesktopEntryCommand(
            const UCDesktopEntry& entry,
            const std::vector<std::string>& files = {});

    // How many files an application takes each time it is started.
    enum class DesktopEntryFiles {
        NoFiles,   // none: it opens files from inside itself, or has none to open
        One,       // one (%f, %u): several files are as many starts
        Many       // as many as there are (%F, %U)
    };
    // What its entry says about that, for what hands an application files
    // somebody chose for it - a file dropped on its icon. Exec='s file code
    // says it; with none the program takes no files. A Windows shortcut or a
    // macOS bundle (shortcutPath) says nothing: many, when it names its
    // program. A Microsoft Store application (appUserModelId): none.
    DesktopEntryFiles DesktopEntryTakesFiles(const UCDesktopEntry& entry);

} // namespace UltraCanvas

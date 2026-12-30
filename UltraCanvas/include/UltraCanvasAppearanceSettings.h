// include/UltraCanvasAppearanceSettings.h
// A person's choices over the desktop's look, for every UltraCanvas
// application at once: Appearance.conf in the UltraCanvas settings folder
// (UltraCanvasSettingsFolder.h), the Emoji.conf pattern - every line
// optional, a missing or "system" line meaning "what the host says":
//
//   look=system          system | light | dark
//   accent=system        system | #rrggbb
//   font=system          system | <family>
//   fontsize=system      system | <points>
//   scale=1.0            over the host's text scale, 0.5 to 4
//   contrast=system      system | high | normal
//   lighttext=firm       firm | plain
//   scrollbar=normal     slim | normal | wide          6, 8, 12 px
//   scrollbarshow=always always | pointing | system    system: hidden where the desktop hides them
//   corners=soft         square | soft | round
//
// The last three are the shape of every scrollbar (UltraCanvasTheme::shape);
// a file that leaves one out leaves it to the file under it, so one
// application's own file changes only what it names. A line this version
// does not know is kept and written back: a newer UOS-Settings' choices
// survive an older one.
//
// lighttext is the one line no host has a word for: firm, the default,
// draws light text on a dark ground a second time so it keeps its weight
// (RenderContextCairo::SetLightTextBoost); plain draws every text once.
//
// ApplyTo puts the choices over a HostAppearance the platform read, before
// ULTRACANVAS_HOST_APPEARANCE (which still wins for one run); the source
// gains "+settings". The application reads it with the host, and the
// settings watcher (UltraCanvasSettingsWatcher.h) re-reads it when
// UOS-Settings writes it, so a change reaches a running application as a
// change of the desktop does. On ULTRA OS, where no host sits above the
// desktop, the file is the host.
//
// One application may hold the same choices for itself alone:
// Appearance.<App>.conf beside it, <App> the name the application gave
// Initialize ("Appearance.UltraMail.conf"), read with LoadFor and written
// with SaveFor. The application applies it over Appearance.conf - the
// source gains "+app" - so a person who keeps a light desktop reads their
// mail dark; UltraCanvasApplication::SetAppLook writes its look line, and
// the choice elements of UltraCanvasAppLookChoice.h are the control an
// application's settings show for it.
//
// Version: 1.4.0 - scrollbar, scrollbarshow, corners; lines not known are kept (otherLines)
// Version: 1.3.0 - one application's own file (FileNameFor, FilePathFor, LoadFor, SaveFor);
//                  ApplyTo names the mark the source gains
// Version: 1.2.0 - Save(error): the system's reason when the file cannot be written
// Version: 1.1.1 - Save retries a refused replace, then writes in place
// Version: 1.1.0 - lighttext=firm|plain
// Version: 1.0.0
// Last Modified: 2026-12-30
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasHostAppearance.h"

#include <filesystem>
#include <string>

namespace UltraCanvas {

    struct AppearanceSettings {
        std::string look = "system";       // system | light | dark
        std::string accent = "system";     // system | #rrggbb
        std::string font = "system";       // system | a family
        double fontSize = 0.0;             // 0: system; else points
        double scale = 1.0;                // over the host's text scale
        std::string contrast = "system";   // system | high | normal
        std::string lightText = "firm";    // firm | plain
        std::string scrollbar;             // slim | normal | wide; empty: not said here
        std::string scrollbarShow;         // always | pointing | system; empty: not said here
        std::string corners;               // square | soft | round; empty: not said here
        std::string otherLines;            // the lines this version does not know, as they were

        bool operator==(const AppearanceSettings&) const = default;

        // Every line says "system" and there is none this version does not
        // know: the file changes nothing.
        bool IsSystem() const;

        // The file's text and back. Parse keeps lines it does not know as
        // they are (otherLines), and the default for a value it does not accept (a look that is
        // not light or dark, an accent that is not a colour, a size that is
        // not a positive number, a scale outside 0.5 to 4, a light text that is
        // not firm or plain). Pure.
        static AppearanceSettings Parse(const std::string& text);
        std::string Serialize() const;

        // The choices over what the host said; true when one applied, and
        // then the source gains `mark` ("+settings"; "+app" for one
        // application's own file). Pure.
        bool ApplyTo(HostAppearance& host, const std::string& mark = "+settings") const;

        // <settings folder>/Appearance.conf; empty when the environment names
        // no settings folder.
        static std::filesystem::path FilePath();
        // A missing or unreadable file is the defaults.
        static AppearanceSettings Load();
        // Written beside the file and renamed over it, so an application
        // reading at that moment sees the old setting or the new one. Where
        // the rename is refused because another program has the file open
        // (Windows: the applications reading the last change, a virus
        // scanner) it is tried again for up to half a second, then the file
        // is written in place. False only when it cannot be written at all;
        // `error`, when given, then says why in the system's words ("cannot
        // replace it: Access is denied"), for the person to read.
        bool Save(std::string* error = nullptr) const;

        // ---- one application's own choices, over the file above ----
        // "Appearance.<App>.conf", <App> the name the application gave
        // Initialize with every character a file name cannot hold on some
        // platform (a colon, a space ...) written as '_'. A name that is a
        // path - a program that names itself by argv[0] - counts by its last
        // part, without ".exe": "/opt/x/UltraPress" and "UltraPress.exe" are
        // both "Appearance.UltraPress.conf". Empty for an empty name. Pure.
        static std::string FileNameFor(const std::string& app);
        // <settings folder>/Appearance.<App>.conf; empty when the environment
        // names no settings folder or the name is empty.
        static std::filesystem::path FilePathFor(const std::string& app);
        // A missing or unreadable file is the defaults: every line "system",
        // which changes nothing.
        static AppearanceSettings LoadFor(const std::string& app);
        // Written as Save writes Appearance.conf. A file whose every line
        // says "system" is removed instead: the application follows the
        // shared settings again and leaves nothing behind.
        bool SaveFor(const std::string& app, std::string* error = nullptr) const;
    };

} // namespace UltraCanvas

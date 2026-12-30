// Apps/ArtCreator/ArtCreatorExtension.h
// Where another edition of ArtCreator joins in with features of its own
// (UltraCanvasAppExtension.h). ArtCreator itself registers none.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasAppExtension.h"
#include "UltraCanvasCommandRegistry.h"
#include "UltraCanvasMenuLayout.h"

namespace UltraCanvas {

class ArtCreatorWindow;

class ArtCreatorExtension {
public:
    virtual ~ArtCreatorExtension() = default;

    // A window registers its commands: a command added here can be put in
    // the menus and toolbars (Customise), has its shortcut, and is what a
    // menu entry of ExtendDefaultMenus names. Called for every window.
    virtual void RegisterCommands(ArtCreatorWindow& window, UltraCanvasCommandRegistry& commands) {
        (void)window;
        (void)commands;
    }

    // The program's own arrangement of the menus, by command id. Someone who
    // arranged theirs gets the entry at its place as well, once.
    virtual void ExtendDefaultMenus(MenuLayoutSet& menus) { (void)menus; }
};

} // namespace UltraCanvas

// OS/Linux/UltraCanvasLinuxKeys.h
// INTERNAL: the X keysym to UCKeys table, shared by the X11 backend (XLookupKeysym)
// and the Wayland backend (xkbcommon, whose XKB_KEY_* values are the X keysyms).
// Not a public header.
// Version: 1.1.0 - KeysymNameFor, IsLatinLetter
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasEvent.h"

#include <string>

namespace UltraCanvas {

    // XK_Return -> UCKeys::Enter, XK_a -> UCKeys::A, ...; Unknown for a keysym
    // the framework has no key for.
    UCKeys UCKeyFromKeysym(unsigned long keysym);

    // The keysym's name for a key as a global shortcut spells it (KeyShortcut):
    // "V" -> "v", "Space" -> "space", "PageUp" -> "Prior", ";" -> "semicolon".
    // A name that is a keysym's already ("F5", "XF86AudioPlay") comes back as it is.
    std::string KeysymNameFor(const std::string& key);

    // UCKeys::A to UCKeys::Z: what a key of another layout is looked up for
    // when the layout in use has no Latin letter on it (Ctrl+C in Russian).
    inline bool IsLatinLetter(UCKeys key) { return key >= UCKeys::A && key <= UCKeys::Z; }

} // namespace UltraCanvas

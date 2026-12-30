// include/UltraCanvasKeyShortcut.h
// A key combination as a value: "Super+Shift+S" read, written and compared,
// and taken from a key event. The spelling is the one a shortcut for the whole
// desktop is asked for with (UltraCanvasGlobalShortcut::Start), the same on
// every platform. No user interface in here: a program keeps its shortcuts in
// its settings with it; the field that takes one from the keyboard is
// UltraCanvasShortcutInput.
//
//   KeyShortcut snip = KeyShortcut::Parse("shift+super+s");
//   snip.ToString();                       // "Super+Shift+S"
//   snip == KeyShortcut::Parse("Super+Shift+S");   // true
//
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasEvent.h"

#include <string>

namespace UltraCanvas {

    struct KeyShortcut {
        // As in UCEvent: `meta` is the Super key, the one with the Windows
        // logo on most keyboards.
        bool meta = false;
        bool ctrl = false;
        bool alt = false;
        bool shift = false;
        // "V", "5", ";", "F11", "Space", "Return", "PageUp", "Print"; "" for
        // the Super key alone, and for no shortcut at all.
        std::string key;

        bool IsEmpty() const { return key.empty() && !meta && !ctrl && !alt && !shift; }
        // The Super key pressed and let go by itself.
        bool IsMetaAlone() const { return key.empty() && meta && !ctrl && !alt && !shift; }
        // Whether a program may take it from every other one: the Super key
        // alone, a key with Super, Ctrl or Alt, or one that types and moves
        // nothing (F1 to F24, Print, Pause) with or without Shift. "A", "Shift+A"
        // and "Return" are not - nobody could type them any more.
        bool IsUsableGlobally() const;

        // "Super+Ctrl+Alt+Shift+Key", always in that order; "" when empty.
        std::string ToString() const;
        // Any order and any case; "Win", "Meta" and "Logo" are Super,
        // "Control" is Ctrl. Empty for a text that names no combination: two
        // keys, a key nobody knows, a modifier alone other than Super.
        static KeyShortcut Parse(const std::string& text);

        // The combination a KeyDown says: its modifiers and its key. `key` is
        // empty for the press of a modifier itself and for a key without a
        // name here (the number pad's, a media key).
        static KeyShortcut FromEvent(const UCEvent& event);
        // "V" for UCKeys::V; "" for a modifier and for a key without a name here.
        static std::string KeyName(UCKeys key);

        bool operator==(const KeyShortcut& o) const {
            return meta == o.meta && ctrl == o.ctrl && alt == o.alt && shift == o.shift && key == o.key;
        }
        bool operator!=(const KeyShortcut& o) const { return !(*this == o); }
    };

    // The modifier keys, either of the two on the keyboard.
    inline bool IsShortcutMeta(UCKeys key) { return key == UCKeys::LeftMeta || key == UCKeys::RightMeta; }
    inline bool IsShortcutModifier(UCKeys key) { return key >= UCKeys::LeftShift && key <= UCKeys::RightMeta; }

} // namespace UltraCanvas

# UltraCanvas Shortcut Input

## Overview

**UltraCanvasShortcutInput** is a field that takes a key combination by its
being pressed - what a page of keyboard shortcuts has one of in each row. It
shows the shortcut there is (`Super+V`, or *None*). A click, or Space or
Return while it has the focus, makes it listen; it says *Press the keys…*,
and then the modifiers held so far (`Super+Shift+…`); the next combination is
the new shortcut.

The value is a **KeyShortcut**: a key combination that can be read, written
and compared, spelled as `UltraCanvasGlobalShortcut::Start` takes it
([UltraCanvasDesktopShell](UltraCanvasDesktopShell.md), *Global shortcuts*).
It needs no user interface, so a program's settings can hold one.

**Version:** 1.0.0
**Last Modified:** 2026-12-29
**Author:** UltraCanvas Framework
**Header:** `include/UltraCanvasShortcutInput.h`, `include/UltraCanvasKeyShortcut.h`
**Implementation:** `core/UltraCanvasShortcutInput.cpp`, `core/UltraCanvasKeyShortcut.cpp`

It is an `UltraCanvasButton`: its look, its theme, its focus and its
accessibility are the button's, and everything a button can be given (a
style, a tooltip, a size) it can be given too.

## Usage

<!-- doc-check: void Save(const std::string& text); bool InUse(const std::string& text); std::shared_ptr<UltraCanvasContainer> page; -->

```cpp
#include "UltraCanvasShortcutInput.h"

auto field = CreateShortcutInput("snip", 0, 0, 180, 28);
field->SetShortcut(KeyShortcut::Parse("Super+Shift+S"));
field->onAccept = [](const KeyShortcut& s) { return !InUse(s.ToString()); };
field->onChanged = [](const KeyShortcut& s) { Save(s.ToString()); };   // "" when taken away
page->AddChild(field);
```

## While it listens

| Key | What it does |
|---|---|
| a combination a program may have for itself | is the new shortcut |
| Super, pressed and let go by itself | is the new shortcut (`SetTakesMetaAlone(false)`: is not) |
| Escape | keeps the old shortcut |
| Backspace, Delete | takes the shortcut away |
| Tab, a click elsewhere, another window coming to the front | ends the listening with the old shortcut |
| anything else - `A`, `Shift+A`, Return | is passed over: nobody could type it any more |

A combination that another program holds for the whole desktop - the window
manager's Alt+Tab, Windows' Win+L - never reaches the field, so it cannot be
chosen. Of Super+Space, whose Space the window manager takes for the next
keyboard layout, only the Super key arrives; the field does not take that for
Super by itself, since it watches for the tap with an
`UltraCanvasGlobalShortcut` of its own while it listens (Linux on X11 and
Windows).

The program's own global shortcuts never reach the field either: let them go
while it listens, in `onListening`.

## UltraCanvasShortcutInput

| Member | |
|---|---|
| `CreateShortcutInput(id, x, y, w, h)` | makes one |
| `SetShortcut(shortcut)`, `GetShortcut()` | the shortcut shown; setting it calls nothing |
| `SetTakesMetaAlone(bool)`, `TakesMetaAlone()` | whether Super by itself counts (on) |
| `StartListening()`, `StopListening()`, `IsListening()` | what a click does; ended early, the shortcut stays |
| `onAccept(shortcut)` | asked before a new combination is taken; `false` keeps the old one. Not asked when it is taken away |
| `onChanged(shortcut)` | the person chose another one, or took it away (`IsEmpty()`) |
| `onListening(bool)` | it began or ended listening |

## KeyShortcut

```cpp
KeyShortcut snip = KeyShortcut::Parse("shift+win+s");
std::string text = snip.ToString();                      // "Super+Shift+S"
bool same = snip == KeyShortcut::Parse("Super+Shift+S");   // true
```

| Member | |
|---|---|
| `meta`, `ctrl`, `alt`, `shift`, `key` | the modifiers and the key's name: `V`, `5`, `;`, `F11`, `Space`, `Return`, `PageUp`, `Print` ... |
| `IsEmpty()`, `IsMetaAlone()` | no shortcut; the Super key by itself |
| `IsUsableGlobally()` | whether a program may take it from every other one: Super alone, a key with Super, Ctrl or Alt, or F1 to F24, Print and Pause with or without Shift |
| `ToString()` | `Super+Ctrl+Alt+Shift+Key`, always in that order; `""` when empty |
| `Parse(text)` | any order, any case; `Win`, `Meta` and `Logo` are Super, `Control` is Ctrl; empty for what names no combination |
| `FromEvent(event)` | what a `KeyDown` says; `key` is empty for a modifier itself and for a key without a name here (the number pad, media keys) |
| `KeyName(key)` | `"V"` for `UCKeys::V` |

`IsShortcutMeta(key)` and `IsShortcutModifier(key)` say whether a key is
either Super key, or any modifier.

The spelling is English on every computer: it is what the settings files and
`UltraCanvasGlobalShortcut` read. A letter is the Latin one its key has: with
a Cyrillic or Greek layout active, the key that types `м` is still `V`, as it
is for Ctrl+V.

## Used by

UOS-Settings' *Desktop > Keyboard shortcuts*
([UOSSettings](../UOSSettings/README.md)).

Test: `KeyShortcutTest`.

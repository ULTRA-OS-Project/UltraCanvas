// Apps/UltraToDo/ui/SettingsDialog.h
// UltraToDo's settings page, a dialog. Its first entry is the level of
// management (ToDoSettings.h): Simple, or With task supervision - the
// Start / Pause button and the blinking warnings for a task to start now
// and an overdue one. Then the daily check: whether it warns of the tasks to
// start and the overdue ones, and whether UltraToDo starts with the computer
// so that it can. Nothing changes until Save.
// Version: 0.2.0 - the daily check, starting with the computer
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/ToDoSettings.h"

#include <functional>

namespace UltraCanvas { class UltraCanvasWindowBase; }

namespace UltraToDo {

class SettingsDialog {
public:
    // `startsWithComputer` is what the computer's startup list says now.
    // `onSave` runs once, on Save, with both as the dialog left them.
    static void Show(UltraCanvas::UltraCanvasWindowBase* parent, const ToDoSettings& settings,
                     bool startsWithComputer,
                     std::function<void(const ToDoSettings&, bool startWithComputer)> onSave);
};

} // namespace UltraToDo

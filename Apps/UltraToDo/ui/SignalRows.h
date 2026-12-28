// Apps/UltraToDo/ui/SignalRows.h
// A task's reminders and alarms in its dialog: a row for each - reminder or
// alarm, how much time, and what that is counted from, or a date and a time
// of its own - with a button that takes it off, and below them "Add reminder
// or alarm". Any number of them; from the fifth on the list scrolls.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "core/ToDoTask.h"

#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace UltraCanvas {
class UltraCanvasContainer;
class UltraCanvasDatePicker;
class UltraCanvasDropdown;
class UltraCanvasLabel;
class UltraCanvasSpinner;
class UltraCanvasTimePicker;
}

namespace UltraToDo {

// Owned by whoever waits for the dialog's answer, not by its elements, which
// only know it weakly: its rows are the dialog's own.
class SignalRows : public std::enable_shared_from_this<SignalRows> {
public:
    // The list and its button, to be placed in the dialog's form.
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> Build(const std::vector<ToDoSignal>& signals, bool hasEnd);

    // The reminders and alarms as the rows say they are.
    std::vector<ToDoSignal> Collect() const;

    // Whether the task has a planned end: without one only a date of its own
    // means something, and a new row starts with that.
    void SetHasEnd(bool hasEnd);

    // Adds one, unless there are some already.
    void AddFirst(const ToDoSignal& signal);

    // Runs after a row was added, changed or taken off.
    std::function<void()> onChanged;

private:
    class List;
    struct Row {
        std::shared_ptr<UltraCanvas::UltraCanvasContainer> box;
        UltraCanvas::UltraCanvasDropdown* kind = nullptr;
        UltraCanvas::UltraCanvasSpinner* amount = nullptr;
        UltraCanvas::UltraCanvasDropdown* unit = nullptr;
        UltraCanvas::UltraCanvasDropdown* when = nullptr;
        UltraCanvas::UltraCanvasDatePicker* date = nullptr;
        UltraCanvas::UltraCanvasTimePicker* time = nullptr;
        int64_t givenFor = 0;
    };

    void AddRow(const ToDoSignal& signal);
    void RemoveRow(int number);
    void ShowParts(const Row& row) const;
    void ShowList();
    void Changed();

    List* list_ = nullptr;
    UltraCanvas::UltraCanvasLabel* none_ = nullptr;
    std::vector<std::pair<int, Row>> rows_;   // by the number in their elements' ids
    int nextNumber_ = 0;
    bool hasEnd_ = false;
};

} // namespace UltraToDo
